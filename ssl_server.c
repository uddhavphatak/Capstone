#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <openssl/ssl.h>
#include <openssl/err.h>

#define FAIL    -1
#define BUFFER  1024

int OpenListener(int port)
{
  int sd;
  int opt = 1;
  struct sockaddr_in addr;

  sd = socket(AF_INET, SOCK_STREAM, 0);
  if (sd < 0) 
  {
    perror("Socket creation failed");
    exit(EXIT_FAILURE);
  }

  if (setsockopt(sd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) 
  {
    perror("setsockopt SO_REUSEADDR failed");
    close(sd);
    exit(EXIT_FAILURE);
  }
 
  memset(&addr, 0, sizeof(addr));
  addr.sin_family      = AF_INET;
  addr.sin_port        = htons(port);
  addr.sin_addr.s_addr = INADDR_ANY;

  if (bind(sd, (struct sockaddr *)&addr, sizeof(addr)) < 0) 
  {
    perror("Bind failed");
    close(sd);
    exit(EXIT_FAILURE);
  }
 
  if (listen(sd, 5) < 0) 
  {
    perror("Listen failed");
    close(sd);
    exit(EXIT_FAILURE);
  }

  return sd;
}

int isRoot()
{
  return (getuid() == 0);
}

SSL_CTX *InitServerCTX()
{
  SSL_CTX *ctx;

  OpenSSL_add_all_algorithms();
  SSL_load_error_strings();

  ctx = SSL_CTX_new(TLS_server_method());
  if (ctx == NULL) 
  {
    ERR_print_errors_fp(stderr);
    exit(EXIT_FAILURE);
  }
 
  return ctx;
}

void LoadCertificates(SSL_CTX *ctx, const char *CertFile, const char *KeyFile)
{
  if (SSL_CTX_use_certificate_file(ctx, CertFile, SSL_FILETYPE_PEM) <= 0) 
  {
    ERR_print_errors_fp(stderr);
    exit(EXIT_FAILURE);
  }
 
  if (SSL_CTX_use_PrivateKey_file(ctx, KeyFile, SSL_FILETYPE_PEM) <= 0) 
  {
    ERR_print_errors_fp(stderr);
    exit(EXIT_FAILURE);
  }
 
  if (!SSL_CTX_check_private_key(ctx)) 
  {
    fprintf(stderr, "Private key does not match the certificate public key.\n");
    exit(EXIT_FAILURE);
  }
 
  printf("[+] Certificate and key loaded successfully.\n");
}

void ShowCerts(SSL *ssl)
{
  X509 *cert;
  char *line;

  cert = SSL_get_peer_certificate(ssl);
  if (cert != NULL) 
  {
    printf("Client certificates:\n");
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
    printf("No client certificates presented.\n");
  }
}

void Servlet(SSL *ssl)
{
  char Message_From_Client[BUFFER];
  char message[BUFFER];
  int  bytes;
  pid_t pid;

  if (SSL_accept(ssl) <= 0) 
  {
    ERR_print_errors_fp(stderr);
    return;
  }

  printf("[+] SSL handshake completed.\n");
  printf("    Cipher : %s\n", SSL_get_cipher(ssl));
  ShowCerts(ssl);
 
  pid = fork();
  if (pid < 0) 
  {
    perror("Fork failed");
    return;
  }

  if (pid > 0) 
  {
    waitpid(pid, NULL, 0);
    return;
  }
 
  while (1) 
  {
    memset(Message_From_Client, 0, BUFFER);
   
    bytes = SSL_read(ssl, Message_From_Client, BUFFER - 1);
    if (bytes <= 0) 
    {
      int err = SSL_get_error(ssl, bytes);
      if (err == SSL_ERROR_ZERO_RETURN) 
      {
        printf("Client closed the connection.\n");
      } 
      else 
      {
        ERR_print_errors_fp(stderr);
      }
      break;
    }
   
    printf("Message from client >> %s\n", Message_From_Client);
   
    if (strcmp(Message_From_Client, "end") == 0) 
    {
      printf("Closing connection ...\n");
      break;
    }
   
    printf("Type a message to the client: ");
    fflush(stdout);
   
    memset(message, 0, BUFFER);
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
  }

  SSL_shutdown(ssl);
  SSL_free(ssl);
  close(SSL_get_fd(ssl));  
  exit(EXIT_SUCCESS);     
}

int main(int argc, char *argv[])
{
  SSL_CTX *ctx;
  int      server_fd;
  int      port;

  if (argc != 2) 
  {
    fprintf(stderr, "Usage: %s <port>\n", argv[0]);
    exit(EXIT_FAILURE);
  }
 
  port = atoi(argv[1]);
  if (port <= 0 || port > 65535) 
  {
    fprintf(stderr, "Invalid port number: %s\n", argv[1]);
    exit(EXIT_FAILURE);
  }
 
  printf("CryptChat SSL Server starting ...\n");

  SSL_library_init();

  ctx = InitServerCTX();

  LoadCertificates(ctx, "server.crt", "server.key");

  server_fd = OpenListener(port);
  printf("[+] Listening on port %d ...\n", port);
 
  while (1) 
  {
    struct sockaddr_in client_addr;
    socklen_t          client_len = sizeof(client_addr);
    int                client_fd;
    SSL               *ssl;
   
    client_fd = accept(server_fd,
                       (struct sockaddr *)&client_addr,
		       &client_len);
    if (client_fd < 0) 
    {
      perror("Accept failed");
      continue;  
    }
   
    printf("[+] Client connected: %s:%d\n",
		    inet_ntoa(client_addr.sin_addr),
		    ntohs(client_addr.sin_port));
   
    ssl = SSL_new(ctx);
    SSL_set_fd(ssl, client_fd);
   
    Servlet(ssl);
   
    close(client_fd);
  }
 
  close(server_fd);
  SSL_CTX_free(ctx);
  return 0;
}

# CryptChat Makefile
# Builds plain and SSL versions of server and client
#
# Usage:
#   make          — build everything
#   make plain    — build only the non-SSL versions
#   make ssl      — build only the SSL versions
#   make certs    — generate self-signed certificate + key
#   make clean    — remove all binaries and generated cert files

CC      = gcc
CFLAGS  = -Wall -Wextra -g
LIBS    = -lssl -lcrypto

.PHONY: all plain ssl certs clean

all: plain ssl

plain: server client

ssl: ssl-server ssl-client

server: server.c
	$(CC) $(CFLAGS) server.c -o server

client: client.c
	$(CC) $(CFLAGS) client.c -o client

ssl-server: ssl_server.c
	$(CC) $(CFLAGS) ssl_server.c -o ssl-server $(LIBS)

ssl-client: ssl_client.c
	$(CC) $(CFLAGS) ssl_client.c -o ssl-client $(LIBS)

# Generate a self-signed certificate and private key (valid 365 days)
# You will be prompted to fill in organisation details.
certs:
	openssl req -x509 -nodes -days 365 -newkey rsa:2048 \
		-keyout server.key \
		-out server.crt \
		-subj "/C=IN/ST=MP/L=Indore/O=VIT/OU=CScore/CN=CryptChat"
	@echo "[+] server.crt and server.key generated."

clean:
	rm -f server client ssl-server ssl-client server.crt server.key

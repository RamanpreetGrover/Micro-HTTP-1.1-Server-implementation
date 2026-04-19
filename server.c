#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>

#define PORT 8080
#define BUFFER_SIZE 4096

int main() {
    int server_fd, new_socket;
    struct sockaddr_in address;
    int addrlen = sizeof(address);
    char buffer[BUFFER_SIZE] = {0};
    
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);

    bind(server_fd, (struct sockaddr *)&address, sizeof(address));
    listen(server_fd, 3);
    printf("Server listening on port %d...\n", PORT);

    new_socket = accept(server_fd, (struct sockaddr *)&address, (socklen_t*)&addrlen);
    read(new_socket, buffer, BUFFER_SIZE);

    // Read index.html
    FILE *file = fopen("index.html", "r");
    char file_buffer[BUFFER_SIZE];
    fread(file_buffer, 1, BUFFER_SIZE, file);
    fclose(file);

    // Prepare HTTP response
    char response[BUFFER_SIZE + 100];
    sprintf(response, "HTTP/1.1 200 OK\nContent-Type: text/html\n\n%s", file_buffer);
    
    send(new_socket, response, strlen(response), 0);
    close(new_socket);
    close(server_fd);
    return 0;
}

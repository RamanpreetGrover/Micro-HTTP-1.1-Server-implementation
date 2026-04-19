#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#define PORT 9090
#define BUFFER_SIZE 8192

const char *get_content_type(const char *path) {
    const char *ext = strrchr(path, '.');

    if (ext == NULL) return "text/plain";
    if (strcmp(ext, ".html") == 0) return "text/html";
    if (strcmp(ext, ".css") == 0) return "text/css";
    if (strcmp(ext, ".js") == 0) return "application/javascript";
    if (strcmp(ext, ".png") == 0) return "image/png";
    if (strcmp(ext, ".jpg") == 0 || strcmp(ext, ".jpeg") == 0) return "image/jpeg";
    if (strcmp(ext, ".txt") == 0) return "text/plain";

    return "application/octet-stream";
}

void send_400(int client_socket) {
    const char *body =
        "<!DOCTYPE html><html><head><title>400 Bad Request</title></head>"
        "<body><h1>400 Bad Request</h1><p>Your request could not be processed.</p></body></html>";

    char response[BUFFER_SIZE];
    int content_length = strlen(body);

    int response_length = snprintf(response, sizeof(response),
        "HTTP/1.1 400 Bad Request\r\n"
        "Content-Type: text/html\r\n"
        "Content-Length: %d\r\n"
        "Connection: close\r\n"
        "\r\n"
        "%s",
        content_length, body);

    send(client_socket, response, response_length, 0);
}

void send_404(int client_socket) {
    FILE *file = fopen("404.html", "rb");

    if (file == NULL) {
        const char *body =
            "<!DOCTYPE html><html><head><title>404 Not Found</title></head>"
            "<body><h1>404 Not Found</h1><p>The requested file was not found.</p></body></html>";

        char response[BUFFER_SIZE];
        int content_length = strlen(body);

        int response_length = snprintf(response, sizeof(response),
            "HTTP/1.1 404 Not Found\r\n"
            "Content-Type: text/html\r\n"
            "Content-Length: %d\r\n"
            "Connection: close\r\n"
            "\r\n"
            "%s",
            content_length, body);

        send(client_socket, response, response_length, 0);
        return;
    }

    fseek(file, 0, SEEK_END);
    long file_size = ftell(file);
    rewind(file);

    char *body = malloc(file_size);
    if (body == NULL) {
        fclose(file);
        send_400(client_socket);
        return;
    }

    fread(body, 1, file_size, file);
    fclose(file);

    char header[BUFFER_SIZE];
    int header_length = snprintf(header, sizeof(header),
        "HTTP/1.1 404 Not Found\r\n"
        "Content-Type: text/html\r\n"
        "Content-Length: %ld\r\n"
        "Connection: close\r\n"
        "\r\n",
        file_size);

    send(client_socket, header, header_length, 0);
    send(client_socket, body, file_size, 0);

    free(body);
}

void send_file(int client_socket, const char *path) {
    char file_path[512];

    if (strcmp(path, "/") == 0) {
        strcpy(file_path, "index.html");
    } else {
        snprintf(file_path, sizeof(file_path), ".%s", path);
    }

    FILE *file = fopen(file_path, "rb");
    if (file == NULL) {
        send_404(client_socket);
        return;
    }

    fseek(file, 0, SEEK_END);
    long file_size = ftell(file);
    rewind(file);

    char *body = malloc(file_size);
    if (body == NULL) {
        fclose(file);
        send_400(client_socket);
        return;
    }

    fread(body, 1, file_size, file);
    fclose(file);

    const char *content_type = get_content_type(file_path);

    char header[BUFFER_SIZE];
    int header_length = snprintf(header, sizeof(header),
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %ld\r\n"
        "Connection: close\r\n"
        "\r\n",
        content_type, file_size);

    send(client_socket, header, header_length, 0);
    send(client_socket, body, file_size, 0);

    free(body);
}

int main() {
    int server_fd, client_socket;
    struct sockaddr_in address;
    socklen_t addrlen = sizeof(address);
    char buffer[BUFFER_SIZE];

    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("Socket creation failed");
        return 1;
    }

    int opt = 1;
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt failed");
        close(server_fd);
        return 1;
    }

    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);

    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("Bind failed");
        close(server_fd);
        return 1;
    }

    if (listen(server_fd, 10) < 0) {
        perror("Listen failed");
        close(server_fd);
        return 1;
    }

    printf("Server listening on port %d...\n", PORT);

    while (1) {
        client_socket = accept(server_fd, (struct sockaddr *)&address, &addrlen);
        if (client_socket < 0) {
            perror("Accept failed");
            continue;
        }

        memset(buffer, 0, sizeof(buffer));
        int bytes_read = read(client_socket, buffer, sizeof(buffer) - 1);

        if (bytes_read <= 0) {
            close(client_socket);
            continue;
        }

        printf("\nReceived request:\n%s\n", buffer);

        char method[16], path[256], version[16];

        if (sscanf(buffer, "%15s %255s %15s", method, path, version) != 3) {
            send_400(client_socket);
            close(client_socket);
            continue;
        }

        printf("Method: %s\n", method);
        printf("Path: %s\n", path);
        printf("Version: %s\n", version);

        if (strcmp(method, "GET") != 0) {
            send_400(client_socket);
            close(client_socket);
            continue;
        }

        if (strstr(path, "..") != NULL) {
            send_400(client_socket);
            close(client_socket);
            continue;
        }

        send_file(client_socket, path);
        close(client_socket);
    }

    close(server_fd);
    return 0;
}

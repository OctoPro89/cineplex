#include "http_helpers.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <qnet/http_server.h>


#define _CRTDBG_MAP_ALLOC
#include <crtdbg.h>

void http_write_ok_json(qnet_socket sock, const char* json) {
    size_t string_size = strlen(json);
    char* response = malloc(string_size + 256 /* response */);

    int len = snprintf(
        response,
        string_size + 256,
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: application/json\r\n"
        "Content-Length: %zu\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Connection: close\r\n"
        "\r\n"
        "%s",
        string_size,
        json
    );

    qnet_http_send_all(sock, response, (size_t)len);
    free(response);
}

void http_write_not_found(qnet_socket sock) {
    const char* response =
        "HTTP/1.1 404 Not Found\r\n"
        "Content-Length: 0\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Connection: close\r\n"
        "\r\n";

    qnet_http_send_all(sock, response, strlen(response));
}

void http_write_bad_request(qnet_socket sock) {
    const char* json = "{\"success\":false,\"error\":\"Bad Request\"}";
    char response[512];
    int len = snprintf(
        response,
        sizeof(response),
        "HTTP/1.1 400 Bad Request\r\n"
        "Content-Type: application/json\r\n"
        "Content-Length: %zu\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Connection: close\r\n"
        "\r\n"
        "%s",
        strlen(json),
        json
    );

    qnet_http_send_all(sock, response, (size_t)len);
}

void http_write_internal_error(qnet_socket sock) {
    const char* json = "{\"success\":false,\"error\":\"Internal Server Error\"}";
    char response[512];
    int len = snprintf(
        response,
        sizeof(response),
        "HTTP/1.1 500 Internal Server Error\r\n"
        "Content-Type: application/json\r\n"
        "Content-Length: %zu\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Connection: close\r\n"
        "\r\n"
        "%s",
        strlen(json),
        json
    );

    qnet_http_send_all(sock, response, (size_t)len);
}
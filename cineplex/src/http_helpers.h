#pragma once

#include <qnet/common.h>
#include <qnet/socket.h>

void http_write_ok_json(qnet_socket sock, const char* json);
void http_write_not_found(qnet_socket sock);
void http_write_bad_request(qnet_socket sock);
void http_write_internal_error(qnet_socket sock);
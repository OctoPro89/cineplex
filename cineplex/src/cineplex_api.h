#pragma once

#include <qnet/common.h>
#include <qnet/socket.h>

void cineplex_api_ping_route(qnet_socket client, const char* method, const char* query, const char* body, const char* client_buffer);
void cineplex_api_remux_route(qnet_socket client, const char* method, const char* query, const char* body, const char* client_buffer);
void cineplex_api_remux_status_route(qnet_socket client, const char* method, const char* query, const char* body, const char* client_buffer);
void cineplex_api_db_get_items_route(qnet_socket client, const char* method, const char* query, const char* body, const char* client_buffer);
void cineplex_api_db_get_poster_route(qnet_socket client, const char* method, const char* query, const char* body, const char* client_buffer);
void cineplex_api_stream_item_route(qnet_socket client, const char* method, const char* query, const char* body, const char* client_buffer);
void cineplex_api_tmdb_status(qnet_socket client, const char* method, const char* query, const char* body, const char* client_buffer);
void cineplex_api_tmdb_query_poster(qnet_socket client, const char* method, const char* query, const char* body, const char* client_buffer);
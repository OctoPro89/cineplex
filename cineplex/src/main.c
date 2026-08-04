#include <qnet/network.h>
#include <qnet/http_server.h>
#include <qnet/https_client.h>

#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#include "cineplex_api.h"
#include "cineplex_remux.h"
#include "cineplex_db.h"

qnet_https_client https_client;

int main() {
    qnet_initialize();

    qnet_http_server server;

    if (!qnet_http_server_init(&server, "0.0.0.0", 45000, "web_interface")) {
        printf("Failed to startup qnet server!\n");
        return EXIT_FAILURE;
    }
    qnet_socket_set_option(server.listen_socket, qnet_socket_option_blocking, 1); // IMPORTANT FOR STREAMING
    qnet_http_register_route(&server, "/api/ping", cineplex_api_ping_route);
    qnet_http_register_route(&server, "/api/remux", cineplex_api_remux_route);
    qnet_http_register_route(&server, "/api/remux_status", cineplex_api_remux_status_route);
    qnet_http_register_route(&server, "/api/db/get_items", cineplex_api_db_get_items_route);
    qnet_http_register_route(&server, "/api/db/get_poster", cineplex_api_db_get_poster_route);
    qnet_http_register_route(&server, "/api/stream_item", cineplex_api_stream_item_route);
    qnet_http_register_route(&server, "/api/tmdb_status", cineplex_api_tmdb_status);
    qnet_http_register_route(&server, "/api/tmdb_query_poster", cineplex_api_tmdb_query_poster);

    cineplex_db_init("D:/Media/TV/tv"); // todo folders in folder

    // client for fetching TMDB requests
    if (!qnet_https_client_init(&https_client, "api.themoviedb.org", 443, true)) {
        printf("Failed to startup qnet client, TMDB will not be available\n");
        //return EXIT_FAILURE;
    }

    qnet_https_client_set_header(&https_client, "accept", "application/json");

    while (1)
    {
        cineplex_remux_poll();
        qnet_http_server_poll(&server);
    }

    cineplex_db_destroy();
    qnet_https_client_close(&https_client);
    qnet_http_server_shutdown(&server);
    qnet_shutdown();
}
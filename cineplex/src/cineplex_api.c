#include "cineplex_api.h"
#include "http_helpers.h"
#include "cineplex_remux.h"
#include "cineplex_db.h"

#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#include <qnet/http_server.h>
#include <qnet/https_client.h>

static b8 get_http_url_id(qnet_socket socket, const char* query, u64* out) {
	char id_buffer[12];
	if (!qnet_http_get_param(query, "mediaID", id_buffer, 12)) {
		http_write_bad_request(socket);
		return false;
	}

	if (sscanf(id_buffer, "%llu", out) != 1) {
		http_write_bad_request(socket); // failed to parse number
		return false;
	}

	return true;
}

static b8 get_item_path(qnet_socket socket, u64 id, const char** out) {
	const char* item_path = cineplex_db_get_media_path(id);
	if (!item_path) {
		const char* json = "{\"success\":false,\"error\":\"Bad Request\",\"reason\":\"MediaID did not match any items in CineplexDB\"}";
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

		qnet_http_send_all(socket, response, (size_t)len);
		return false;
	}

	*out = item_path;
	return true;
}

void cineplex_api_ping_route(qnet_socket client, const char* method, const char* query, const char* body, const char* client_buffer) {
	http_write_ok_json(client, "{\"success\":true}");
}

void cineplex_api_remux_route(qnet_socket client, const char* method, const char* query, const char* body, const char* client_buffer) {
	u64 id = 0;
	if (!get_http_url_id(client, query, &id)) { return; }
	const char* item_path;
	if (!get_item_path(client, id, &item_path)) { return; }
	cineplex_remux_start(item_path, "D:/Programming/C/cineplex/cineplex/web_interface/out.mp4");
	http_write_ok_json(client, "{\"success\":true}");
}

void cineplex_api_remux_status_route(qnet_socket client, const char* method, const char* query, const char* body, const char* client_buffer) {
	cineplex_remux_send_status(client);
}

void cineplex_api_db_get_items_route(qnet_socket client, const char* method, const char* query, const char* body, const char* client_buffer) {
	cineplex_db_send_items(client);
}

void cineplex_api_db_get_poster_route(qnet_socket client, const char* method, const char* query, const char* body, const char* client_buffer) {
	u64 id = 0;
	if (!get_http_url_id(client, query, &id)) { return; }
	cineplex_db_send_poster(client, client_buffer, id);
}

// TODO: patch up qnet_http_send_file
void cineplex_api_stream_item_route(qnet_socket client, const char* method, const char* query, const char* body, const char* client_buffer) {
	// remuxed file
	char id_buffer[6];
	if (qnet_http_get_param(query, "mediaID", id_buffer, 6) && _stricmp(id_buffer, "remux") == 0) {
		qnet_http_send_file(client, "D:/Programming/C/cineplex/cineplex/web_interface/out.mp4", client_buffer);
	}

	u64 id = 0;
	if (!get_http_url_id(client, query, &id)) { return; }
	const char* item_path;
	if (!get_item_path(client, id, &item_path)) { return; }
	qnet_http_send_file(client, item_path, client_buffer);
}

// -- CLIENT REQUESTS --
// TODO: add to qnet lib
static int is_unescaped(unsigned char c) {
	return
		(c >= 'A' && c <= 'Z') ||
		(c >= 'a' && c <= 'z') ||
		(c >= '0' && c <= '9') ||
		c == '-' ||
		c == '_' ||
		c == '.' ||
		c == '!' ||
		c == '~' ||
		c == '*' ||
		c == '\'' ||
		c == '(' ||
		c == ')';
}

char* encode_uri_component(const char* str) {
	static const char hex[] = "0123456789ABCDEF";

	size_t len = strlen(str);

	// Worst case: every byte becomes "%XX"
	char* out = malloc(len * 3 + 1);
	if (!out)
		return NULL;

	char* p = out;

	while (*str) {
		unsigned char c = (unsigned char)*str++;

		if (is_unescaped(c)) {
			*p++ = c;
		}
		else {
			*p++ = '%';
			*p++ = hex[c >> 4];
			*p++ = hex[c & 0x0F];
		}
	}

	*p = '\0';
	return out;
}

static const char* tmdb_api_key = "79cbac3db9c905007710f79faf47502e";

void cineplex_api_tmdb_status(qnet_socket client, const char* method, const char* query, const char* body, const char* client_buffer) {
	qnet_http_response resp = { 0 };
	qnet_http_response_init(&resp);
	char buf1[150];
	snprintf(buf1, 150, "/3/search/multi?api_key=%s&query=", tmdb_api_key);

	// prevent race conditions, multithreading is a headache...
	qnet_https_client https_client;
	if (!qnet_https_client_init(&https_client, "api.themoviedb.org", 443, true)) {
		printf("Failed to startup qnet client, TMDB will not be available\n");
		return;
	}
	if (!qnet_https_client_get(&https_client, buf1, &resp, true)) {
		qnet_https_client_close(&https_client);
		http_write_internal_error(client);
		qnet_http_response_free(&resp);
		return;
	}
	qnet_https_client_close(&https_client);

	const char* base =
		"HTTP/1.1 200 OK\r\n"
		"Content-Type: application/json\r\n"
		"Access-Control-Allow-Origin: *\r\n"
		"Connection: close\r\n"
		"\r\n";

	if (resp.status_code != 200) { http_write_bad_request(client); return; }
	http_write_ok_json(client, "{\"success\":true}");
	qnet_http_response_free(&resp);
}

void cineplex_api_tmdb_query_poster(qnet_socket client, const char* method, const char* query, const char* body, const char* client_buffer) {
	char query_buffer[200];
	if (!qnet_http_get_param(query, "query", query_buffer, 200)) {
		http_write_bad_request(client);
		return;
	}

	qnet_http_response resp = { 0 };
	qnet_http_response_init(&resp);
	char buf1[150];
	snprintf(buf1, 150, "/3/search/multi?api_key=%s&query=%s", tmdb_api_key, query_buffer);
	qnet_https_client https_client;
	if (!qnet_https_client_init(&https_client, "api.themoviedb.org", 443, true)) {
		printf("Failed to startup qnet client, TMDB will not be available\n");
		return;
	}
	if (!qnet_https_client_get(&https_client, buf1, &resp, true)) {
		qnet_https_client_close(&https_client);
		http_write_internal_error(client);
		qnet_http_response_free(&resp);
		return;
	}
	qnet_https_client_close(&https_client);

	const char* base =
		"HTTP/1.1 200 OK\r\n"
		"Content-Type: application/json\r\n"
		"Access-Control-Allow-Origin: *\r\n"
		"Connection: close\r\n"
		"\r\n";

	if (resp.status_code != 200) { http_write_bad_request(client); return; }
	char* buf = malloc(resp.body.length + strlen(base) + 1);
	snprintf(buf, resp.body.length + strlen(base) + 1, "%s%s", base, resp.body.data);

	int out = 0;
	qnet_socket_send(client, buf, resp.body.length + (i32)strlen(base), &out, NULL);

	free(buf);
	qnet_http_response_free(&resp);
}
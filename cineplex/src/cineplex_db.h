#pragma once
#include <qnet/common.h>
#include <qnet/socket.h>

// metadata
typedef struct {
	/* nullable */ char title[128];
	b8 title_present;
	//const char* air_date;
	int season;
	int episode;
} db_item_meta;

typedef struct {
	char begin_air_date[128];
	b8 begin_air_date_present;
	char description[1024];
	b8 description_present;
	int num_seasons;
	db_item_meta* items;
	u32 items_count;
} db_meta;

typedef struct {
	u64 id;
	char* path;
	b8 remux_available;
} cineplex_db_item;

typedef struct
{
	u64 id;
	char* title;
	char* folder;
	char* poster_path;
	cineplex_db_item* files;
	u64 file_count;
	db_meta meta;
	int meta_status_code;
} cineplex_library_item;

typedef struct {
	cineplex_library_item* library;
	u64 library_count;
	const char* current_folder_path;
} cineplex_db;

void cineplex_db_init(const char* folder_path);
void cineplex_db_destroy();
void cineplex_db_send_items(qnet_socket socket);
void cineplex_db_send_poster(qnet_socket socket, const char* req, u64 id);
const char* cineplex_db_get_media_path(u64 media_id);
void cineplex_db_rescan();
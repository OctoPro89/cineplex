//
// TODO: META STATUS CODE, check allocs, check send buffer size in http_helpers.c
//

#include "cineplex_db.h"
#include "cineplex_remux.h"

#include <qnet/http_server.h>
#include <qnet/qjson.h>
#include "http_helpers.h"

#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#define _CRTDBG_MAP_ALLOC
#include <crtdbg.h>
#include <assert.h>

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

static cineplex_db g_db;

static const qjson_field db_item_meta_fields[3] = {
    QJSON_FIELD_NULLABLE_STRING(title, db_item_meta, 128),
    {
        "season",
        QJSON_TYPE_I32,
        QJSON_F_NONE,
        offsetof(db_item_meta, season),
        0,
        NULL,
        0,
        0,
        0,
        0,
        0,
        0,
        0
    },
    {
        "episode",
        QJSON_TYPE_I32,
        QJSON_F_NONE,
        offsetof(db_item_meta, episode),
        0,
        NULL,
        0,
        0,
        0,
        0,
        0,
        0,
        0
    }
};

static const qjson_field db_meta_fields[4] = {
    QJSON_FIELD_NULLABLE_STRING(begin_air_date, db_meta, 128),
    QJSON_FIELD_NULLABLE_STRING(description, db_meta, 1024),
    {
        "num_seasons",
        QJSON_TYPE_I32,
        QJSON_F_NONE,
        offsetof(db_meta, num_seasons),
        0,
        NULL,
        0,
        0,
        0,
        0,
        0,
        0,
        0
    },
    QJSON_FIELD_STRUCT_ARRAY(items, QJSON_F_NONE, db_meta, db_item_meta, db_item_meta_fields, 128, items_count),
};

static int metadata_fill(const char* json_filepath, db_meta* out) {
    memset(out, 0, sizeof(*out));

    FILE* f = fopen(json_filepath, "rb");
    if (!f) {
        return 1;
    }

    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return 1;
    }
    long file_size = ftell(f);
    if (file_size < 0) {
        fclose(f);
        return 1;
    }
    rewind(f);

    char* buffer = (char*)malloc(file_size + 1);
    if (!buffer) {
        fclose(f);
        return 1;
    }

    size_t read_bytes = fread(buffer, 1, file_size, f);
    fclose(f);

    if (read_bytes != (size_t)file_size) {
        free(buffer);
        return 1;
    }

    buffer[file_size] = '\0';

    qjson_error err = { 0 };
    qjson_result result = qjson_deserialize(out, db_meta_fields, _countof(db_meta_fields), buffer, &err);

    if (result != QJSON_OK || err.code != QJSON_OK) { return 2; }

    free(buffer);

    return 0;
}

static void metadata_destroy(db_meta* meta) {
    if (meta && meta->items) { free(meta->items); }
}

static void add_library_item(const char* folder);

static b8 scan_library_root(const char* root) {
    char search[MAX_PATH];
    snprintf(search, sizeof(search), "%s\\*", root);

    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(search, &fd);

    if (hFind == INVALID_HANDLE_VALUE) { return false; }

    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) { continue; }
        if (!strcmp(fd.cFileName, ".")) { continue; }
        if (!strcmp(fd.cFileName, "..")) { continue; }

        char folder[MAX_PATH];
        snprintf(folder, sizeof(folder), "%s\\%s", root, fd.cFileName);
        add_library_item(folder);

    } while (FindNextFileA(hFind, &fd));

    FindClose(hFind);

    return true;
}

static u64 g_next_media_id = 0;

static void add_media_file(cineplex_library_item* item, const char* path, b8 remux_available) {
    item->files = realloc(item->files, sizeof(cineplex_db_item) * (item->file_count + 1));

    cineplex_db_item* file = &item->files[item->file_count++];
    memset(file, 0, sizeof(cineplex_db_item));

    file->id = g_next_media_id++;
    file->path = _strdup(path);
    file->remux_available = remux_available;
}

static b8 make_existing_remux_path(const char* original, char* out, size_t out_size)
{
    cineplex_remux_make_remux_path(original, out, out_size);

    DWORD attr = GetFileAttributesA(out);

    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

static void scan_directory_recursive(cineplex_library_item* item, const char* folder) {
    char search[MAX_PATH];
    snprintf(search, sizeof(search), "%s\\*", folder);

    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(search, &fd);

    if (hFind == INVALID_HANDLE_VALUE)
        return;

    do {
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) {
            continue;
        }

        char fullPath[MAX_PATH];

        snprintf(fullPath, sizeof(fullPath), "%s\\%s", folder, fd.cFileName);

        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            // skip remux dir
            if (_stricmp(fd.cFileName, "remux") == 0)
                continue;
            // recurse into subdirectory
            scan_directory_recursive(item, fullPath);
        }
        else {
            const char* ext = strrchr(fd.cFileName, '.');

            if (!ext) { continue; }

            if (_stricmp(ext, ".mkv") == 0 || _stricmp(ext, ".mp4") == 0) {
                char remux[MAX_PATH];
                if (make_existing_remux_path(fullPath, remux, sizeof(remux))) { add_media_file(item, remux, true); }
                else { add_media_file(item, fullPath, false); }
            }

            if (_stricmp(fd.cFileName, "db_meta.json") == 0) {
                db_meta meta;
                char buf[MAX_PATH];
                snprintf(buf, MAX_PATH, "%s/db_meta.json", folder);
                item->meta_status_code = metadata_fill(buf, &meta);
                item->meta = meta;
            }

            // later:
            // .mp4
            // .avi
            // .webm
        }

    } while (FindNextFileA(hFind, &fd));

    FindClose(hFind);
}

static void add_library_item(const char* folder) {
    g_db.library = realloc(g_db.library, sizeof(cineplex_library_item) * (g_db.library_count + 1));

    cineplex_library_item* item = &g_db.library[g_db.library_count];
    memset(item, 0, sizeof(cineplex_library_item));

    item->id = g_db.library_count;
    item->folder = _strdup(folder);

    const char* name = strrchr(folder, '\\');
    item->title = _strdup(name ? name + 1 : folder);

    scan_directory_recursive(item, item->folder);

    char poster[MAX_PATH];
    snprintf(poster, MAX_PATH, "%s/cover.jpg", item->folder);
    item->poster_path = _strdup(poster);

    ++g_db.library_count;
}

static void get_title(const char* path, char* out, size_t size) {
    const char* name = strrchr(path, '/');
    if (!name)
        name = strrchr(path, '\\');

    name = name ? name + 1 : path;

    strncpy(out, name, size);
    out[size - 1] = '\0';

    char* dot = strrchr(out, '.');
    if (dot)
        *dot = '\0';
}

// goofy windows backslashes
static void json_escape(char* input)
{
    for (char* p = input; *p; p++)
    {
        if (*p == '\\')
            *p = '/';
    }
}

void cineplex_db_init(const char* folder_path) {
	memset(&g_db, 0, sizeof(g_db));
    g_db.current_folder_path = folder_path;
    if (!scan_library_root(folder_path)) {
        printf("[CINEPLEX DB]: Invalid folder path!\n");
        exit(1);
    }
    cineplex_library_item* item = &g_db.library[5];
    int i = 0;
}

void cineplex_db_destroy() {
    for (u64 i = 0; i < g_db.library_count; ++i) {
        cineplex_library_item* item = &g_db.library[i];

        if (item->title)
            free(item->title);

        if (item->folder)
            free(item->folder);

        if (item->poster_path)
            free(item->poster_path);

        for (u64 j = 0; j < item->file_count; ++j) {
            if (item->files[j].path)
                free(item->files[j].path);
        }

        free(item->files);

        if (item->meta_status_code == 0 && item->meta.items && item->meta.items_count) {
            metadata_destroy(&item->meta);
        }
    }

    free(g_db.library);

    g_db.library = NULL;
    g_db.library_count = 0;
    g_next_media_id = 0;
}

// TODO: real solution
#define SEND_SIZE (1024 * 1024)
void cineplex_db_send_items(qnet_socket socket) {
    char* buf = malloc(SEND_SIZE);

    if (!buf) { return; }

    memset(buf, 0, SEND_SIZE);
    int advance_ptr = 0;
    advance_ptr += snprintf(buf, SEND_SIZE, "{\"success\":true,\"items\":[");

    for (u64 i = 0; i < g_db.library_count; ++i) {
        cineplex_library_item* item = &g_db.library[i];

        assert(item->meta.items_count == item->file_count && "JSON is invalid!");

        advance_ptr += snprintf(
            &buf[advance_ptr],
            SEND_SIZE - advance_ptr,
            "{\"id\":%llu,\"title\":\"%s\",\"meta\":{\"begin_air_date\":\"%s\",\"num_seasons\":%d,\"description\":\"%s\"},\"files\":[",
            item->id,
            item->title,
            item->meta.begin_air_date_present ? item->meta.begin_air_date : "Unknown",
            item->meta.num_seasons,
            item->meta.description_present ? item->meta.description : ""
        );

        for (u64 j = 0; j < item->file_count; ++j)
        {
            cineplex_db_item* file = &item->files[j];
            json_escape(file->path);

            advance_ptr += snprintf(
                &buf[advance_ptr],
                SEND_SIZE - advance_ptr,
                "{\"id\":%llu,\"path\":\"%s\",\"title\":\"%s\",\"season\":%u,\"episode\":%u,\"remux_available\":\"%s\"}%s",
                file->id,
                file->path,
                item->meta.items[j].title_present ? item->meta.items[j].title : file->path,
                item->meta.items[j].season,
                item->meta.items[j].episode,
                file->remux_available ? "true" : "false",
                (j == item->file_count - 1) ? "" : ","
            );
        }

        advance_ptr += snprintf(&buf[advance_ptr], SEND_SIZE - advance_ptr, "]}%s", (i == g_db.library_count - 1) ? "" : ",");
    }

    advance_ptr += snprintf(&buf[advance_ptr], SEND_SIZE - advance_ptr, "]}");

    http_write_ok_json(socket, buf);
    free(buf);
}

void cineplex_db_send_poster(qnet_socket socket, const char* req, u64 id) {
    if (id >= g_db.library_count) {
        http_write_not_found(socket);
        return;
    }

    qnet_http_send_file(socket, g_db.library[id].poster_path, req);
}

// TODO: optimize
const char* cineplex_db_get_media_path(u64 media_id) {
    for (u64 i = 0; i < g_db.library_count; ++i) {
        cineplex_library_item* item = &g_db.library[i];

        for (u64 j = 0; j < item->file_count; ++j) {
            if (item->files[j].id == media_id) {
                return item->files[j].path;
            }
        }
    }

    return NULL;
}

void cineplex_db_rescan() {
    cineplex_db_destroy();
    cineplex_db_init(g_db.current_folder_path);
}
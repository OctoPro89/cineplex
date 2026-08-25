//
// TODO: burn bitmap subs, handle weird subs
//

#include "cineplex_remux.h"
#include "cineplex_db.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <qnet/http_server.h>

#include "http_helpers.h"

#define _CRTDBG_MAP_ALLOC
#include <crtdbg.h>

static cineplex_remux_job g_remux;

#define COMMAND_BUFFER_SIZE 1024

b8 cineplex_get_duration_seconds(const char* filename, double* out_duration)
{
    if (!filename || !out_duration)
        return false;

    *out_duration = 0.0;

    char cmd[1024];
    snprintf(
        cmd,
        sizeof(cmd),
        "ffprobe.exe "
        "-v error "
        "-show_entries format=duration "
        "-of default=noprint_wrappers=1:nokey=1 "
        "\"%s\"",
        filename);

    SECURITY_ATTRIBUTES sa;
    ZeroMemory(&sa, sizeof(sa));
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE readPipe = NULL;
    HANDLE writePipe = NULL;

    if (!CreatePipe(&readPipe, &writePipe, &sa, 0))
        return false;

    SetHandleInformation(readPipe, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOA si;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = writePipe;
    si.hStdError = writePipe; // capture errors too
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);

    PROCESS_INFORMATION pi;
    ZeroMemory(&pi, sizeof(pi));

    if (!CreateProcessA(
        NULL,
        cmd,
        NULL,
        NULL,
        TRUE,
        CREATE_NO_WINDOW,
        NULL,
        NULL,
        &si,
        &pi))
    {
        CloseHandle(readPipe);
        CloseHandle(writePipe);
        return false;
    }

    CloseHandle(writePipe);

    char output[256];
    DWORD total = 0;

    while (total < sizeof(output) - 1)
    {
        DWORD bytesRead = 0;

        if (!ReadFile(
            readPipe,
            output + total,
            sizeof(output) - 1 - total,
            &bytesRead,
            NULL))
        {
            break;
        }

        if (bytesRead == 0)
            break;

        total += bytesRead;
    }

    output[total] = '\0';

    WaitForSingleObject(pi.hProcess, INFINITE);

    DWORD exitCode = 1;
    GetExitCodeProcess(pi.hProcess, &exitCode);

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    CloseHandle(readPipe);

    if (exitCode != 0)
    {
        printf("ffprobe failed:\n%s\n", output);
        return false;
    }

    *out_duration = atof(output);

    printf("Duration: %.3f seconds\n", *out_duration);

    return *out_duration > 0.0;
}

b8 cineplex_remux_start(const char* inf, const char* outf) {
    if (g_remux.state == cineplex_remux_state_running)
        return false;

    if (!cineplex_get_duration_seconds(inf, &g_remux.duration_seconds))
    {
        printf("Couldn't determine video duration.\n");
        return false;
    }

    printf("Remuxing '%s' to '%s'\n", inf, outf);
    /*
        ffmpeg ^
        -i input.mkv ^
        -map 0:v:0 ^
        -map 0:a:0? ^
        -c:v libx265 ^
        -tag:v hvc1 ^
        -preset medium ^
        -crf 22 ^
        -c:a aac ^
        -b:a 192k ^
        -movflags +faststart ^
        output.mp4
    */

    STARTUPINFOA startup_info;
    memset(&startup_info, 0, sizeof(STARTUPINFOA));
    startup_info.cb = sizeof(STARTUPINFOA);

    PROCESS_INFORMATION process_info;
    memset(&process_info, 0, sizeof(PROCESS_INFORMATION));

    char* cmd_buf = malloc(COMMAND_BUFFER_SIZE);
    memset(cmd_buf, 0, COMMAND_BUFFER_SIZE);
    // USE CPU
    //snprintf(cmd_buf, 400, "ffmpeg.exe -i \"%s\" -map 0:v:0 -map 0:a:0? -c:v libx265 -tag:v hvc1 -preset medium -crf 22 -c:a aac -b:a 192k -movflags +faststart \"%s\"", inf, outf);

    // USE GPU
    // NOTE: may fail due to blu-ray subtitles
    //snprintf(cmd_buf, COMMAND_BUFFER_SIZE, "ffmpeg.exe -hwaccel cuda -hwaccel_output_format cuda -i \"%s\" -map 0:v:0 -map 0:a:0? -c:v hevc_nvenc -preset p5 -tag:v hvc1 -c:a aac -b:a 192k -movflags +faststart \"%s\"", inf, outf);
    snprintf(
        cmd_buf,
        COMMAND_BUFFER_SIZE,
        "ffmpeg.exe "
        "-hwaccel cuda "
        "-hwaccel_output_format cuda "
        "-i \"%s\" "
        "-map 0:v:0 "
        "-map 0:a:0? "
        "-map 0:s? "
        //"-map 0 "
        "-c:v hevc_nvenc "
        "-preset p5 "
        "-tag:v hvc1 "
        "-c:a aac "
        "-b:a 192k "
        "-c:s mov_text "
        "-movflags +faststart "
        "-progress pipe:1 "
        "-nostats "
        "\"%s\"",
        inf,
        outf
    );

    printf("%s\n", cmd_buf);

    SECURITY_ATTRIBUTES sa;
    ZeroMemory(&sa, sizeof(sa));
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    if (!CreatePipe(&g_remux.progress_read, &g_remux.progress_write, &sa, 0)) {
        return false;
    }

    // parent keeps the read end only
    SetHandleInformation(g_remux.progress_read, HANDLE_FLAG_INHERIT, 0);

    startup_info.dwFlags |= STARTF_USESTDHANDLES;

    startup_info.hStdOutput = g_remux.progress_write;
    startup_info.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    startup_info.hStdInput = GetStdHandle(STD_INPUT_HANDLE);

    if (!CreateProcessA(
        NULL,               // use command line parsing
        cmd_buf,                // must be writable
        NULL,
        NULL,
        TRUE, // needed for pipe
        CREATE_NO_WINDOW,   // don't pop up a console
        NULL,
        NULL,
        &startup_info,
        &g_remux.process_info)) {
        free(cmd_buf);
        printf("CreateProcess failed (%lu)\n", GetLastError());
        g_remux.state = cineplex_remux_state_failed;
        return false;
    }

    free(cmd_buf);

    CloseHandle(g_remux.process_info.hThread);

    g_remux.state = cineplex_remux_state_running;
    g_remux.progress = 0.0f;

    CloseHandle(g_remux.progress_write);
    g_remux.progress_write = NULL;

    return true;
}

void cineplex_remux_poll() {
    if (g_remux.state != cineplex_remux_state_running)
        return;

    DWORD available = 0;
    PeekNamedPipe(g_remux.progress_read, NULL, 0, NULL, &available, NULL);

    if (available) {
        char buf[512];
        DWORD bytesRead;
        ReadFile(g_remux.progress_read, buf, min(sizeof(buf) - 1, available), &bytesRead, NULL);
        buf[bytesRead] = 0;
        printf("%s", buf);

        char* p = strstr(buf, "out_time_ms=");

        if (p)
        {
            long long us = _strtoi64(p + 12, NULL, 10);
            double seconds = us / 1000000.0;
            g_remux.progress = (float)((seconds / g_remux.duration_seconds) * 100.0);
            if (g_remux.progress > 100.0f)
                g_remux.progress = 100.0f;
        }
    }

    DWORD exitCode;

    if (!GetExitCodeProcess(g_remux.process_info.hProcess, &exitCode))
        return;

    if (exitCode == STILL_ACTIVE)
        return;

    CloseHandle(g_remux.process_info.hProcess);

    if (exitCode == 0) {
        g_remux.state = cineplex_remux_state_idle;
        printf("Remux finished successfully.\n");
    }
    else {
        g_remux.state = cineplex_remux_state_failed;
        g_remux.progress = 0.0f;
        printf("Remux failed (exit code %lu)\n", exitCode);
    }

    g_remux.progress = 100.0f;

    // rescan db after updating properties
    cineplex_db_rescan();

    printf("Remux finished.\n");
}

static inline const char* state_to_str(cineplex_remux_state state) {
    switch (state) {
    case cineplex_remux_state_idle:
        return "Idle";
    case cineplex_remux_state_running:
        return "Running";
    case cineplex_remux_state_failed:
        return "Failed";
    }

    return "(null)";
}

void cineplex_remux_send_status(qnet_socket socket) {
    char buf[256];
    snprintf(buf, 256, "{\"success\":true, \"progress\": %.2f, \"state\": \"%s\"}", g_remux.progress, state_to_str(g_remux.state));
    http_write_ok_json(socket, buf);
}

void cineplex_remux_make_remux_path(const char* input, char* output, size_t output_size)
{
    const char* slash = strrchr(input, '\\');
    if (!slash)
        slash = strrchr(input, '/');

    const char* filename = slash ? slash + 1 : input;

    size_t dir_len = slash ? (size_t)(slash - input + 1) : 0;

    char basename[MAX_PATH];
    strncpy(basename, filename, sizeof(basename));
    basename[sizeof(basename) - 1] = '\0';

    char* dot = strrchr(basename, '.');
    if (dot)
        *dot = '\0';

    snprintf(output,output_size, "%.*sremux\\%s.mp4", (int)dir_len, input, basename);
}
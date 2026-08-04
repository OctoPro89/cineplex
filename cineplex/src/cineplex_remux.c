#include "cineplex_remux.h"
#include <stdio.h>
#include <string.h>
#include <qnet/http_server.h>
#include "http_helpers.h"

static cineplex_remux_job g_remux;

b8 cineplex_remux_start(const char* inf, const char* outf) {
    if (g_remux.state == cineplex_remux_state_running)
        return false;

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

    char cmd_buf[400];
    // USE CPU
    //snprintf(cmd_buf, 400, "ffmpeg.exe -i \"%s\" -map 0:v:0 -map 0:a:0? -c:v libx265 -tag:v hvc1 -preset medium -crf 22 -c:a aac -b:a 192k -movflags +faststart \"%s\"", inf, outf);

    // USE GPU
    snprintf(cmd_buf, sizeof(cmd_buf), "ffmpeg.exe -hwaccel cuda -hwaccel_output_format cuda -i \"%s\" -map 0:v:0 -map 0:a:0? -c:v hevc_nvenc -preset p5 -tag:v hvc1 -c:a aac -b:a 192k -movflags +faststart \"%s\"", inf, outf);

    printf("%s\n", cmd_buf);

    if (!CreateProcessA(
        NULL,               // use command line parsing
        cmd_buf,                // must be writable
        NULL,
        NULL,
        FALSE,
        CREATE_NO_WINDOW,   // don't pop up a console
        NULL,
        NULL,
        &startup_info,
        &g_remux.process_info)) {
        printf("CreateProcess failed (%lu)\n", GetLastError());
        return false;
    }

    CloseHandle(g_remux.process_info.hThread);

    g_remux.state = cineplex_remux_state_running;
    g_remux.progress = 0.0f;

    return true;
}

void cineplex_remux_poll() {
    if (!g_remux.state == cineplex_remux_state_running)
        return;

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
        printf("Remux failed (exit code %lu)\n", exitCode);
    }

    g_remux.progress = 100.0f;

    printf("Remux finished.\n");
}

static inline const char* state_to_str(cineplex_remux_state state) {
    switch (state) {
    case cineplex_remux_state_idle:
        return "Idle";
    case cineplex_remux_state_running:
        return "Running";
    case cineplex_remux_state_finished:
        return "Finished";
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
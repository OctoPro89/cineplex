#pragma once

#include <qnet/common.h>
#include <qnet/socket.h>

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

typedef enum cineplex_remux_state {
    cineplex_remux_state_idle,
    cineplex_remux_state_running,
    cineplex_remux_state_finished,
    cineplex_remux_state_failed
} cineplex_remux_state;

typedef struct cineplex_remux_job {
    cineplex_remux_state state;

    char input[256];
    char output[256];

    float progress;

    PROCESS_INFORMATION process_info;
} cineplex_remux_job;

b8 cineplex_remux_start(const char* inf, const char* outf);
void cineplex_remux_poll();
void cineplex_remux_send_status(qnet_socket socket);
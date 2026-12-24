#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "microlink.h"

typedef struct {
    microlink_state_t vpn_state;
    uint32_t vpn_ip;
    uint16_t peer_count;
    uint32_t wifi_ip;
    int8_t rssi;
    uint32_t heap_free;
    uint32_t heap_minimum;
    uint32_t uptime_seconds;
    bool setup_mode;
} cyd_ui_snapshot_t;

void cyd_ui_start(void);
void cyd_ui_publish(const cyd_ui_snapshot_t *snapshot);

#ifndef ML_MAP_STREAM_H
#define ML_MAP_STREAM_H

#include "ml_json_stream.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ML_MAP_STREAM_MAX_EPS 8
#define ML_MAP_STREAM_PF_BUF  1024

typedef struct {
    uint32_t ip;
    uint16_t port;
    bool is_ipv6;
} ml_map_ep_t;

typedef struct {
    bool has_ip4;
    uint32_t vpn_ip;
    bool has_ip6;
    uint8_t vpn_ip6[16];
    uint16_t home_derp;
    char key[80];
    char key_expiry[32];
    bool expired;
    bool has_expired;
} ml_map_self_t;

typedef struct {
    int64_t node_id;
    char hostname[64];
    uint8_t public_key[32];
    bool key_valid;
    uint8_t disco_key[32];
    bool disco_valid;
    uint32_t vpn_ip;
    uint8_t vpn_ip6[16];
    bool has_ip6;
    bool online;
    bool online_valid;
    uint16_t derp_region;
    ml_map_ep_t endpoints[ML_MAP_STREAM_MAX_EPS];
    int endpoint_count;
} ml_map_peer_t;

typedef struct {
    char hostname[64];
    char ipv4[16];
    char ipv6[46];
    uint16_t stun_port;
    uint16_t derp_port;
    bool stun_only;
} ml_map_derp_node_t;

typedef struct {
    uint16_t region_id;
    char code[8];
    bool avoid;
    ml_map_derp_node_t nodes[4];
    uint8_t node_count;
} ml_map_derp_region_t;

typedef struct {
    void (*on_self_node)(void *ctx, const ml_map_self_t *self);
    void (*on_peer)(void *ctx, const ml_map_peer_t *peer, bool full_list);
    void (*on_peers_sync_done)(void *ctx, bool full_list, unsigned peer_count);
    void (*on_peer_removed)(void *ctx, int64_t node_id, const uint8_t key32[32], bool key_valid);
    void (*on_peer_patch)(void *ctx, const ml_map_peer_t *patch);
    void (*on_derp_map_begin)(void *ctx);
    void (*on_derp_region)(void *ctx, const ml_map_derp_region_t *region);
    void (*on_derp_map_end)(void *ctx);
    void (*on_packet_filter)(void *ctx, const char *json_obj, size_t len);
} ml_map_stream_cbs_t;

typedef struct ml_map_stream ml_map_stream_t;

ml_map_stream_t *ml_map_stream_create(const ml_map_stream_cbs_t *cbs, void *ctx);
void ml_map_stream_reset(ml_map_stream_t *s);
void ml_map_stream_destroy(ml_map_stream_t *s);
ml_json_stream_result_t ml_map_stream_feed(ml_map_stream_t *s,
                                           const void *bytes, size_t len,
                                           bool final);
size_t ml_map_stream_workspace_bytes(void);

#ifdef __cplusplus
}
#endif

#endif

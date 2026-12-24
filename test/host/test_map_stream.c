#include "ml_map_stream.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int self_calls;
    uint32_t self_ip;
    uint16_t self_derp;
    bool self_expired;
    int peer_calls;
    int full_done;
    int delta_done;
    int removed_calls;
    int64_t removed_id;
    int patch_calls;
    int64_t patch_id;
    bool patch_online;
    uint16_t patch_derp;
    int derp_begins;
    int derp_regions;
    int derp_ends;
    int pf_calls;
    char pf_last[1024];
} rec_t;

static void on_self(void *ctx, const ml_map_self_t *s) {
    rec_t *r = ctx; r->self_calls++;
    r->self_ip = s->vpn_ip; r->self_derp = s->home_derp; r->self_expired = s->expired;
}
static void on_peer(void *ctx, const ml_map_peer_t *p, bool full) {
    rec_t *r = ctx; r->peer_calls++; (void)full;
    if (r->peer_calls == 1) {
        assert(p->node_id == 42);
        assert(strcmp(p->hostname, "peer1.tail.ts.net") == 0);
        assert(p->key_valid);
        assert(p->disco_valid);
        assert(p->online == true);
        assert(p->derp_region == 11);
        assert(p->endpoint_count == 1);
        assert(p->endpoints[0].port == 41641);
    }
}
static void on_done(void *ctx, bool full, unsigned n) {
    rec_t *r = ctx; (void)n;
    if (full) r->full_done++; else r->delta_done++;
}
static void on_rm(void *ctx, int64_t id, const uint8_t key32[32], bool kv) {
    rec_t *r = ctx; (void)key32; (void)kv;
    r->removed_calls++; r->removed_id = id;
}
static void on_patch(void *ctx, const ml_map_peer_t *p) {
    rec_t *r = ctx; r->patch_calls++;
    r->patch_id = p->node_id; r->patch_online = p->online; r->patch_derp = p->derp_region;
}
static void on_db(void *ctx) { ((rec_t *)ctx)->derp_begins++; }
static void on_dr(void *ctx, const ml_map_derp_region_t *reg) {
    rec_t *r = ctx; r->derp_regions++;
    if (r->derp_regions == 1) {
        assert(reg->region_id == 9);
        assert(strcmp(reg->code, "dfw") == 0);
        assert(reg->node_count == 1);
        assert(strcmp(reg->nodes[0].hostname, "derp9d.tailscale.com") == 0);
    }
}
static void on_de(void *ctx) { ((rec_t *)ctx)->derp_ends++; }
static void on_pf(void *ctx, const char *j, size_t n) {
    rec_t *r = ctx; r->pf_calls++;
    assert(n < sizeof(r->pf_last));
    memcpy(r->pf_last, j, n + 1);
}

static ml_json_stream_result_t run_chunks(const char *s, size_t n, size_t chunk, rec_t *r) {
    ml_map_stream_cbs_t cbs = {
        on_self, on_peer, on_done, on_rm, on_patch, on_db, on_dr, on_de, on_pf
    };
    memset(r, 0, sizeof(*r));
    ml_map_stream_t *ms = ml_map_stream_create(&cbs, r);
    assert(ms);
    size_t off = 0;
    ml_json_stream_result_t res = ML_JSON_STREAM_OK;
    while (off < n) {
        size_t take = n - off < chunk ? n - off : chunk;
        res = ml_map_stream_feed(ms, s + off, take, off + take == n);
        if (res < 0) break;
        off += take;
    }
    ml_map_stream_destroy(ms);
    return res;
}

static char *big_fixture(size_t target_len) {
    const char *head =
        "{\"Node\":{\"Addresses\":[\"100.114.124.24/32\"],\"HomeDERP\":9,\"Expired\":false,\"Key\":\"nodekey:0001\"},"
        "\"HugeIgnored\":\"";
    const char *mid =
        "\",\"DERPMap\":{\"Regions\":{\"9\":{\"RegionID\":9,\"RegionCode\":\"dfw\",\"Nodes\":[{\"HostName\":\"derp9d.tailscale.com\",\"IPv4\":\"1.2.3.4\",\"STUNPort\":3478,\"DERPPort\":443}]}}},"
        "\"PacketFilter\":[{\"SrcIPs\":[\"*\"],\"DstPorts\":[{\"IP\":\"*\",\"Ports\":{\"First\":0,\"Last\":65535}}]}],"
        "\"Peers\":[{\"ID\":42,\"Name\":\"peer1.tail.ts.net.\",\"Key\":\"nodekey:0000000000000000000000000000000000000000000000000000000000000001\","
        "\"DiscoKey\":\"discokey:0000000000000000000000000000000000000000000000000000000000000002\","
        "\"Addresses\":[\"100.76.2.47/32\"],\"Online\":true,\"HomeDERP\":11,\"Endpoints\":[\"192.168.15.87:41641\"]}";
    const char *pad_peer =
        ",{\"ID\":99,\"Name\":\"pad.tail.ts.net.\",\"Key\":\"nodekey:0000000000000000000000000000000000000000000000000000000000000003\","
        "\"Addresses\":[\"100.99.99.99/32\"],\"Online\":false,\"HomeDERP\":9,\"Endpoints\":[]}";
    const char *tail =
        "],\"PeersRemoved\":[77],\"PeersChangedPatch\":[{\"NodeID\":42,\"Online\":false,\"DERPRegion\":9}]}";

    size_t huge_len = 5000;
    size_t cap = target_len + huge_len + 4096;
    char *buf = malloc(cap);
    assert(buf);
    size_t p = 0;
    memcpy(buf + p, head, strlen(head)); p += strlen(head);
    memset(buf + p, 'A', huge_len); p += huge_len; /* tests truncation without failure */
    memcpy(buf + p, mid, strlen(mid)); p += strlen(mid);
    while (p + strlen(pad_peer) + strlen(tail) < target_len) {
        memcpy(buf + p, pad_peer, strlen(pad_peer)); p += strlen(pad_peer);
    }
    memcpy(buf + p, tail, strlen(tail)); p += strlen(tail);
    buf[p] = '\0';
    return buf;
}

int main(void) {
    printf("map_stream workspace: %zu bytes\n", ml_map_stream_workspace_bytes());
    assert(ml_map_stream_workspace_bytes() < 6144u);

    const size_t sizes[] = { 28000, 65000, 130000 };
    for (size_t i = 0; i < 3; i++) {
        char *fx = big_fixture(sizes[i]);
        size_t n = strlen(fx);
        rec_t r;
        assert(run_chunks(fx, n, 1, &r) == ML_JSON_STREAM_OK);
        assert(r.self_calls == 1 && r.self_derp == 9 && !r.self_expired);
        assert(r.self_ip == ((100u << 24) | (114u << 16) | (124u << 8) | 24u));
        assert(r.derp_begins == 1 && r.derp_regions == 1 && r.derp_ends == 1);
        assert(r.pf_calls == 1 && strstr(r.pf_last, "PacketFilter") != NULL);
        assert(r.peer_calls >= 1 && r.full_done == 1);
        assert(r.removed_calls == 1 && r.removed_id == 77);
        assert(r.patch_calls == 1 && r.patch_id == 42 && !r.patch_online && r.patch_derp == 9);
        assert(run_chunks(fx, n, 7, &r) == ML_JSON_STREAM_OK);
        assert(run_chunks(fx, n, 4096, &r) == ML_JSON_STREAM_OK);
        free(fx);
    }
    puts("map_stream: 28KB/65KB/130KB fragmented + oversized field truncation PASS");
    return 0;
}

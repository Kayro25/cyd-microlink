#include "ml_map_stream.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
    SEC_NONE = 0,
    SEC_NODE,
    SEC_PEERS,        /* full list ("Peers" or "peers") */
    SEC_PEERS_DELTA,  /* "PeersChanged" */
    SEC_PEERS_REMOVED,
    SEC_PEERS_PATCH,
    SEC_DERPMAP,
    SEC_PF            /* PacketFilter / PacketFilters */
} map_sec_t;

struct ml_map_stream {
    ml_json_stream_t *js;
    ml_map_stream_cbs_t cbs;
    void *ctx;

    map_sec_t sec;
    unsigned sec_depth;
    bool in_peer_obj;
    bool in_addr_arr;
    bool in_ep_arr;
    bool in_derp_regions;
    bool in_derp_region;
    bool in_derp_nodes;
    bool in_derp_node;
    unsigned derp_depth;
    unsigned peer_count;
    bool got_addr_v4;

    ml_map_self_t self;
    ml_map_peer_t peer;
    ml_map_derp_region_t region;
    ml_map_derp_node_t dnode;

    /* Small raw JSON builder for PacketFilter / PacketFilters */
    char pf[ML_MAP_STREAM_PF_BUF];
    size_t pf_len;
    bool pf_overflow;
    bool pf_need_comma[8];
    unsigned pf_depth;
};

static int hex_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static bool parse_key32(const char *s, const char *prefix, uint8_t out[32]) {
    if (!s) return false;
    size_t plen = strlen(prefix);
    if (strncmp(s, prefix, plen) == 0) s += plen;
    for (int i = 0; i < 32; i++) {
        int hi = hex_val(s[i * 2]);
        int lo = hex_val(s[i * 2 + 1]);
        if (hi < 0 || lo < 0) return false;
        out[i] = (uint8_t)((hi << 4) | lo);
    }
    return s[64] == '\0';
}

static bool parse_ip4_cidr(const char *s, uint32_t *out) {
    unsigned a, b, c, d;
    if (sscanf(s, "%u.%u.%u.%u", &a, &b, &c, &d) != 4) return false;
    if (a > 255 || b > 255 || c > 255 || d > 255) return false;
    *out = ((uint32_t)a << 24) | ((uint32_t)b << 16) | ((uint32_t)c << 8) | (uint32_t)d;
    return true;
}

static bool parse_ip6_cidr(const char *s, uint8_t out[16]) {
    if (!s || !strchr(s, ':')) return false;
    char buf[64];
    size_t len = 0;
    while (s[len] && s[len] != '/' && len < sizeof(buf) - 1) {
        buf[len] = s[len];
        len++;
    }
    buf[len] = '\0';
    uint16_t words[8] = {0};
    int left = 0, right = 0, dbl = -1;
    uint16_t rwords[8] = {0};
    const char *p = buf;
    while (*p) {
        if (*p == ':') {
            if (p[1] == ':') {
                if (dbl >= 0) return false;
                dbl = left;
                p += 2;
                if (!*p) break;
                continue;
            }
            p++;
            continue;
        }
        unsigned val = 0;
        int digits = 0;
        while (*p && *p != ':') {
            int h = hex_val(*p++);
            if (h < 0 || ++digits > 4) return false;
            val = (val << 4) | (unsigned)h;
        }
        if (dbl < 0) {
            if (left >= 8) return false;
            words[left++] = (uint16_t)val;
        } else {
            if (right >= 8) return false;
            rwords[right++] = (uint16_t)val;
        }
    }
    if (dbl < 0) {
        if (left != 8) return false;
    } else {
        if (left + right > 7) return false;
        for (int i = 0; i < right; i++) words[8 - right + i] = rwords[i];
    }
    for (int i = 0; i < 8; i++) {
        out[i * 2] = (uint8_t)(words[i] >> 8);
        out[i * 2 + 1] = (uint8_t)(words[i] & 0xff);
    }
    return true;
}

static bool parse_ep4(const char *s, uint32_t *ip_out, uint16_t *port_out) {
    unsigned a, b, c, d, port;
    if (sscanf(s, "%u.%u.%u.%u:%u", &a, &b, &c, &d, &port) != 5) return false;
    if (a > 255 || b > 255 || c > 255 || d > 255 || port > 65535) return false;
    *ip_out = ((uint32_t)a << 24) | ((uint32_t)b << 16) | ((uint32_t)c << 8) | (uint32_t)d;
    *port_out = (uint16_t)port;
    return true;
}

static int parse_derp_legacy(const char *s) {
    if (!s) return 0;
    const char *colon = strrchr(s, ':');
    if (!colon) return 0;
    int r = atoi(colon + 1);
    return r > 0 ? r : 0;
}

static int64_t parse_i64(const char *s) {
    if (!s) return 0;
    return (int64_t)strtoll(s, NULL, 10);
}

static void pf_append(ml_map_stream_t *m, const char *s, size_t n) {
    if (m->pf_overflow || m->pf_len + n >= sizeof(m->pf)) {
        m->pf_overflow = true;
        return;
    }
    memcpy(m->pf + m->pf_len, s, n);
    m->pf_len += n;
    m->pf[m->pf_len] = '\0';
}

static void pf_append_escaped(ml_map_stream_t *m, const char *s, size_t n) {
    pf_append(m, "\"", 1);
    for (size_t i = 0; i < n && !m->pf_overflow; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == '"' || c == '\\') {
            char esc[2] = { '\\', (char)c };
            pf_append(m, esc, 2);
        } else if (c >= 0x20) {
            pf_append(m, (const char *)&c, 1);
        }
    }
    pf_append(m, "\"", 1);
}

static void pf_handle(ml_map_stream_t *m, const ml_json_event_t *e) {
    if (m->pf_overflow) return;
    if (e->is_key) {
        if (m->pf_depth < 8 && m->pf_need_comma[m->pf_depth]) pf_append(m, ",", 1);
        if (m->pf_depth < 8) m->pf_need_comma[m->pf_depth] = false;
        pf_append_escaped(m, e->text, e->text_len);
        pf_append(m, ":", 1);
        return;
    }
    if (!e->key && m->pf_depth < 8 && m->pf_need_comma[m->pf_depth] &&
        e->type != ML_JSON_EV_OBJECT_END && e->type != ML_JSON_EV_ARRAY_END) {
        pf_append(m, ",", 1);
    }
    switch (e->type) {
        case ML_JSON_EV_OBJECT_BEGIN:
            pf_append(m, "{", 1);
            if (++m->pf_depth < 8) m->pf_need_comma[m->pf_depth] = false;
            else m->pf_overflow = true;
            break;
        case ML_JSON_EV_OBJECT_END:
            pf_append(m, "}", 1);
            if (m->pf_depth > 0) m->pf_depth--;
            if (m->pf_depth < 8) m->pf_need_comma[m->pf_depth] = true;
            break;
        case ML_JSON_EV_ARRAY_BEGIN:
            pf_append(m, "[", 1);
            if (++m->pf_depth < 8) m->pf_need_comma[m->pf_depth] = false;
            else m->pf_overflow = true;
            break;
        case ML_JSON_EV_ARRAY_END:
            pf_append(m, "]", 1);
            if (m->pf_depth > 0) m->pf_depth--;
            if (m->pf_depth < 8) m->pf_need_comma[m->pf_depth] = true;
            break;
        case ML_JSON_EV_STRING:
            pf_append_escaped(m, e->text, e->text_len);
            if (m->pf_depth < 8) m->pf_need_comma[m->pf_depth] = true;
            break;
        case ML_JSON_EV_NUMBER:
            pf_append(m, e->text, e->text_len);
            if (m->pf_depth < 8) m->pf_need_comma[m->pf_depth] = true;
            break;
        case ML_JSON_EV_TRUE:
            pf_append(m, "true", 4);
            if (m->pf_depth < 8) m->pf_need_comma[m->pf_depth] = true;
            break;
        case ML_JSON_EV_FALSE:
            pf_append(m, "false", 5);
            if (m->pf_depth < 8) m->pf_need_comma[m->pf_depth] = true;
            break;
        case ML_JSON_EV_NULL:
            pf_append(m, "null", 4);
            if (m->pf_depth < 8) m->pf_need_comma[m->pf_depth] = true;
            break;
    }
}

static bool on_event(void *ctx, const ml_json_event_t *e) {
    ml_map_stream_t *m = (ml_map_stream_t *)ctx;
    if (e->is_key && e->depth > 1 && m->sec != SEC_PF) return true;

    /* Root object member transitions (depth 1) */
    if (m->sec == SEC_NONE && e->depth == 1 && !e->is_key && e->key) {
        if (strcmp(e->key, "Node") == 0 && e->type == ML_JSON_EV_OBJECT_BEGIN) {
            m->sec = SEC_NODE; m->sec_depth = 1; m->in_addr_arr = false; m->got_addr_v4 = false;
            memset(&m->self, 0, sizeof(m->self));
        } else if ((strcmp(e->key, "Peers") == 0 || strcmp(e->key, "peers") == 0) &&
                   e->type == ML_JSON_EV_ARRAY_BEGIN) {
            m->sec = SEC_PEERS; m->sec_depth = 1; m->peer_count = 0; m->in_peer_obj = false;
        } else if (strcmp(e->key, "PeersChanged") == 0 && e->type == ML_JSON_EV_ARRAY_BEGIN) {
            m->sec = SEC_PEERS_DELTA; m->sec_depth = 1; m->peer_count = 0; m->in_peer_obj = false;
        } else if (strcmp(e->key, "PeersRemoved") == 0 && e->type == ML_JSON_EV_ARRAY_BEGIN) {
            m->sec = SEC_PEERS_REMOVED; m->sec_depth = 1;
        } else if (strcmp(e->key, "PeersChangedPatch") == 0 && e->type == ML_JSON_EV_ARRAY_BEGIN) {
            m->sec = SEC_PEERS_PATCH; m->sec_depth = 1; m->in_peer_obj = false;
        } else if (strcmp(e->key, "DERPMap") == 0 && e->type == ML_JSON_EV_OBJECT_BEGIN) {
            m->sec = SEC_DERPMAP; m->sec_depth = 1;
            m->in_derp_regions = m->in_derp_region = m->in_derp_nodes = m->in_derp_node = false;
            if (m->cbs.on_derp_map_begin) m->cbs.on_derp_map_begin(m->ctx);
        } else if ((strcmp(e->key, "PacketFilter") == 0 || strcmp(e->key, "PacketFilters") == 0) &&
                   (e->type == ML_JSON_EV_ARRAY_BEGIN || e->type == ML_JSON_EV_OBJECT_BEGIN)) {
            m->sec = SEC_PF; m->sec_depth = 1;
            m->pf_len = 0; m->pf_overflow = false; m->pf_depth = 0;
            memset(m->pf_need_comma, 0, sizeof(m->pf_need_comma));
            pf_append(m, "{\"PacketFilter\":", 16);
            pf_handle(m, e);
        }
        return true;
    }

    switch (m->sec) {
    case SEC_NODE:
        if (m->in_addr_arr && e->depth == 3 && e->type == ML_JSON_EV_ARRAY_END) {
            m->in_addr_arr = false;
        } else if (e->depth == 2 && e->type == ML_JSON_EV_OBJECT_END) {
            if (m->cbs.on_self_node) m->cbs.on_self_node(m->ctx, &m->self);
            m->sec = SEC_NONE;
        } else if (e->depth == 2 && e->key) {
            if (strcmp(e->key, "Addresses") == 0 && e->type == ML_JSON_EV_ARRAY_BEGIN) {
                m->in_addr_arr = true;
            } else if (strcmp(e->key, "HomeDERP") == 0 && e->type == ML_JSON_EV_NUMBER) {
                int r = atoi(e->text);
                if (r > 0) m->self.home_derp = (uint16_t)r;
            } else if (strcmp(e->key, "DERP") == 0 && e->type == ML_JSON_EV_STRING && m->self.home_derp == 0) {
                int r = parse_derp_legacy(e->text);
                if (r > 0) m->self.home_derp = (uint16_t)r;
            } else if (strcmp(e->key, "Key") == 0 && e->type == ML_JSON_EV_STRING && !e->truncated) {
                strncpy(m->self.key, e->text, sizeof(m->self.key) - 1);
            } else if (strcmp(e->key, "KeyExpiry") == 0 && e->type == ML_JSON_EV_STRING && !e->truncated) {
                strncpy(m->self.key_expiry, e->text, sizeof(m->self.key_expiry) - 1);
            } else if (strcmp(e->key, "Expired") == 0 && (e->type == ML_JSON_EV_TRUE || e->type == ML_JSON_EV_FALSE)) {
                m->self.has_expired = true;
                m->self.expired = (e->type == ML_JSON_EV_TRUE);
            }
        } else if (m->in_addr_arr && e->depth == 3 && e->type == ML_JSON_EV_STRING && !e->truncated) {
            if (!m->got_addr_v4 && parse_ip4_cidr(e->text, &m->self.vpn_ip)) {
                m->got_addr_v4 = true; m->self.has_ip4 = true;
            } else if (!m->self.has_ip6 && parse_ip6_cidr(e->text, m->self.vpn_ip6)) {
                m->self.has_ip6 = true;
            }
        }
        break;

    case SEC_PEERS:
    case SEC_PEERS_DELTA:
    case SEC_PEERS_PATCH:
        if (m->in_peer_obj && m->in_addr_arr && e->depth == 4 && e->type == ML_JSON_EV_ARRAY_END) {
            m->in_addr_arr = false;
        } else if (m->in_peer_obj && m->in_ep_arr && e->depth == 4 && e->type == ML_JSON_EV_ARRAY_END) {
            m->in_ep_arr = false;
        } else if (m->in_peer_obj && e->depth == 3 && e->type == ML_JSON_EV_OBJECT_END) {
            m->in_peer_obj = false;
            if (m->sec == SEC_PEERS_PATCH) {
                if (m->cbs.on_peer_patch) m->cbs.on_peer_patch(m->ctx, &m->peer);
            } else {
                if (!m->peer.online_valid) { m->peer.online = false; m->peer.online_valid = true; }
                m->peer_count++;
                if (m->cbs.on_peer) m->cbs.on_peer(m->ctx, &m->peer, m->sec == SEC_PEERS);
            }
        } else if (!m->in_peer_obj && e->depth == 2 && e->type == ML_JSON_EV_ARRAY_END) {
            if (m->sec == SEC_PEERS || m->sec == SEC_PEERS_DELTA) {
                if (m->cbs.on_peers_sync_done) m->cbs.on_peers_sync_done(m->ctx, m->sec == SEC_PEERS, m->peer_count);
            }
            m->sec = SEC_NONE;
        } else if (e->depth == 2 && e->type == ML_JSON_EV_OBJECT_BEGIN && !m->in_peer_obj) {
            m->in_peer_obj = true; m->in_addr_arr = false; m->in_ep_arr = false; m->got_addr_v4 = false;
            memset(&m->peer, 0, sizeof(m->peer));
        } else if (m->in_peer_obj && e->depth == 3 && e->key) {
            if ((strcmp(e->key, "ID") == 0 || strcmp(e->key, "NodeID") == 0) && e->type == ML_JSON_EV_NUMBER) {
                m->peer.node_id = parse_i64(e->text);
            } else if (strcmp(e->key, "Name") == 0 && e->type == ML_JSON_EV_STRING && !e->truncated) {
                strncpy(m->peer.hostname, e->text, sizeof(m->peer.hostname) - 1);
                size_t hl = strlen(m->peer.hostname);
                if (hl > 0 && m->peer.hostname[hl - 1] == '.') m->peer.hostname[hl - 1] = '\0';
            } else if (strcmp(e->key, "Key") == 0 && e->type == ML_JSON_EV_STRING && !e->truncated) {
                m->peer.key_valid = parse_key32(e->text, "nodekey:", m->peer.public_key);
            } else if (strcmp(e->key, "DiscoKey") == 0 && e->type == ML_JSON_EV_STRING && !e->truncated) {
                m->peer.disco_valid = parse_key32(e->text, "discokey:", m->peer.disco_key);
            } else if (strcmp(e->key, "Online") == 0 && (e->type == ML_JSON_EV_TRUE || e->type == ML_JSON_EV_FALSE)) {
                m->peer.online = (e->type == ML_JSON_EV_TRUE);
                m->peer.online_valid = true;
            } else if ((strcmp(e->key, "HomeDERP") == 0 || strcmp(e->key, "DERPRegion") == 0) && e->type == ML_JSON_EV_NUMBER) {
                int r = atoi(e->text);
                if (r > 0) m->peer.derp_region = (uint16_t)r;
            } else if (strcmp(e->key, "DERP") == 0 && e->type == ML_JSON_EV_STRING && m->peer.derp_region == 0) {
                int r = parse_derp_legacy(e->text);
                if (r > 0) m->peer.derp_region = (uint16_t)r;
            } else if (strcmp(e->key, "Addresses") == 0 && e->type == ML_JSON_EV_ARRAY_BEGIN) {
                m->in_addr_arr = true;
            } else if (strcmp(e->key, "Endpoints") == 0 && e->type == ML_JSON_EV_ARRAY_BEGIN) {
                m->in_ep_arr = true;
            }
        } else if (m->in_peer_obj && m->in_addr_arr && e->depth == 4 && e->type == ML_JSON_EV_STRING && !e->truncated) {
            if (!m->got_addr_v4 && parse_ip4_cidr(e->text, &m->peer.vpn_ip)) {
                m->got_addr_v4 = true;
            } else if (!m->peer.has_ip6 && parse_ip6_cidr(e->text, m->peer.vpn_ip6)) {
                m->peer.has_ip6 = true;
            }
        } else if (m->in_peer_obj && m->in_ep_arr && e->depth == 4 && e->type == ML_JSON_EV_STRING && !e->truncated) {
            if (m->peer.endpoint_count < ML_MAP_STREAM_MAX_EPS) {
                uint32_t ip; uint16_t port;
                if (parse_ep4(e->text, &ip, &port)) {
                    m->peer.endpoints[m->peer.endpoint_count].ip = ip;
                    m->peer.endpoints[m->peer.endpoint_count].port = port;
                    m->peer.endpoints[m->peer.endpoint_count].is_ipv6 = false;
                    m->peer.endpoint_count++;
                }
            }
        }
        break;

    case SEC_PEERS_REMOVED:
        if (e->depth == 2 && e->type == ML_JSON_EV_NUMBER) {
            if (m->cbs.on_peer_removed) m->cbs.on_peer_removed(m->ctx, parse_i64(e->text), NULL, false);
        } else if (e->depth == 2 && e->type == ML_JSON_EV_STRING && !e->truncated) {
            uint8_t k[32];
            if (parse_key32(e->text, "nodekey:", k)) {
                if (m->cbs.on_peer_removed) m->cbs.on_peer_removed(m->ctx, 0, k, true);
            }
        } else if (e->depth == 2 && e->type == ML_JSON_EV_ARRAY_END) {
            m->sec = SEC_NONE;
        }
        break;

    case SEC_DERPMAP:
        if (m->in_derp_node && e->depth == 6 && e->type == ML_JSON_EV_OBJECT_END) {
            m->in_derp_node = false;
            if (m->region.node_count < 4) {
                m->region.nodes[m->region.node_count++] = m->dnode;
            }
        } else if (m->in_derp_nodes && e->depth == 5 && e->type == ML_JSON_EV_ARRAY_END) {
            m->in_derp_nodes = false;
        } else if (m->in_derp_region && !m->in_derp_nodes && e->depth == 4 && e->type == ML_JSON_EV_OBJECT_END) {
            m->in_derp_region = false;
            if (m->cbs.on_derp_region) m->cbs.on_derp_region(m->ctx, &m->region);
        } else if (m->in_derp_regions && !m->in_derp_region && e->depth == 3 && e->type == ML_JSON_EV_OBJECT_END) {
            m->in_derp_regions = false;
        } else if (!m->in_derp_regions && e->depth == 2 && e->type == ML_JSON_EV_OBJECT_END) {
            if (m->cbs.on_derp_map_end) m->cbs.on_derp_map_end(m->ctx);
            m->sec = SEC_NONE;
        } else if (!m->in_derp_regions && e->depth == 2 && e->key &&
                   strcmp(e->key, "Regions") == 0 && e->type == ML_JSON_EV_OBJECT_BEGIN) {
            m->in_derp_regions = true;
        } else if (m->in_derp_regions && !m->in_derp_region && e->depth == 3 &&
                   e->type == ML_JSON_EV_OBJECT_BEGIN) {
            m->in_derp_region = true; m->in_derp_nodes = false; m->in_derp_node = false;
            memset(&m->region, 0, sizeof(m->region));
        } else if (m->in_derp_region && !m->in_derp_nodes && e->depth == 4 && e->key) {
            if (strcmp(e->key, "RegionID") == 0 && e->type == ML_JSON_EV_NUMBER) {
                m->region.region_id = (uint16_t)atoi(e->text);
            } else if (strcmp(e->key, "RegionCode") == 0 && e->type == ML_JSON_EV_STRING && !e->truncated) {
                strncpy(m->region.code, e->text, sizeof(m->region.code) - 1);
            } else if (strcmp(e->key, "Avoid") == 0 && e->type == ML_JSON_EV_TRUE) {
                m->region.avoid = true;
            } else if (strcmp(e->key, "Nodes") == 0 && e->type == ML_JSON_EV_ARRAY_BEGIN) {
                m->in_derp_nodes = true;
            }
        } else if (m->in_derp_nodes && !m->in_derp_node && e->depth == 5 &&
                   e->type == ML_JSON_EV_OBJECT_BEGIN) {
            m->in_derp_node = true;
            memset(&m->dnode, 0, sizeof(m->dnode));
        } else if (m->in_derp_node && e->depth == 6 && e->key) {
            if (strcmp(e->key, "HostName") == 0 && e->type == ML_JSON_EV_STRING && !e->truncated) {
                strncpy(m->dnode.hostname, e->text, sizeof(m->dnode.hostname) - 1);
            } else if (strcmp(e->key, "IPv4") == 0 && e->type == ML_JSON_EV_STRING && !e->truncated) {
                strncpy(m->dnode.ipv4, e->text, sizeof(m->dnode.ipv4) - 1);
            } else if (strcmp(e->key, "IPv6") == 0 && e->type == ML_JSON_EV_STRING && !e->truncated) {
                strncpy(m->dnode.ipv6, e->text, sizeof(m->dnode.ipv6) - 1);
            } else if (strcmp(e->key, "STUNPort") == 0 && e->type == ML_JSON_EV_NUMBER) {
                m->dnode.stun_port = (uint16_t)atoi(e->text);
            } else if (strcmp(e->key, "DERPPort") == 0 && e->type == ML_JSON_EV_NUMBER) {
                m->dnode.derp_port = (uint16_t)atoi(e->text);
            } else if (strcmp(e->key, "STUNOnly") == 0 && e->type == ML_JSON_EV_TRUE) {
                m->dnode.stun_only = true;
            }
        }
        break;

    case SEC_PF:
        pf_handle(m, e);
        if (m->pf_depth == 0) {
            pf_append(m, "}", 1);
            if (!m->pf_overflow && m->cbs.on_packet_filter) {
                m->cbs.on_packet_filter(m->ctx, m->pf, m->pf_len);
            }
            m->sec = SEC_NONE;
        }
        break;

    default:
        break;
    }
    return true;
}

ml_map_stream_t *ml_map_stream_create(const ml_map_stream_cbs_t *cbs, void *ctx) {
    ml_map_stream_t *s = (ml_map_stream_t *)calloc(1, sizeof(*s));
    if (!s) return NULL;
    s->js = ml_json_stream_create(on_event, s);
    if (!s->js) { free(s); return NULL; }
    ml_json_stream_set_truncate_long(s->js, true);
    if (cbs) s->cbs = *cbs;
    s->ctx = ctx;
    return s;
}

void ml_map_stream_reset(ml_map_stream_t *s) {
    if (!s) return;
    ml_json_stream_reset(s->js);
    s->sec = SEC_NONE;
    s->sec_depth = 0;
    s->in_peer_obj = s->in_addr_arr = s->in_ep_arr = false;
    s->in_derp_regions = s->in_derp_region = s->in_derp_nodes = s->in_derp_node = false;
    s->peer_count = 0;
    s->got_addr_v4 = false;
    s->pf_len = 0;
    s->pf_overflow = false;
    s->pf_depth = 0;
}

void ml_map_stream_destroy(ml_map_stream_t *s) {
    if (!s) return;
    ml_json_stream_destroy(s->js);
    free(s);
}

ml_json_stream_result_t ml_map_stream_feed(ml_map_stream_t *s,
                                           const void *bytes, size_t len,
                                           bool final) {
    if (!s || !s->js) return ML_JSON_STREAM_INVALID;
    return ml_json_stream_feed(s->js, bytes, len, final);
}

size_t ml_map_stream_workspace_bytes(void) {
    return sizeof(ml_map_stream_t) + ml_json_stream_workspace_bytes();
}

#include "ml_json_stream.h"
#include <stdlib.h>
#include <string.h>

typedef enum { L_NONE, L_STRING, L_NUMBER, L_LITERAL } lex_t;
typedef enum { C_OBJ, C_ARR } container_t;
typedef struct {
    container_t kind;
    uint8_t state;
    char key[ML_JSON_STREAM_KEY_MAX + 1];
    size_t key_len;
    bool key_trunc;
} frame_t;
struct ml_json_stream {
    ml_json_event_fn fn; void *ctx;
    frame_t stack[ML_JSON_STREAM_DEPTH_MAX]; unsigned depth;
    char text[ML_JSON_STREAM_STRING_MAX + 1]; size_t text_len;
    size_t seen;
    lex_t lex; bool escape; uint8_t unicode_left; uint32_t unicode;
    uint16_t high_surrogate; const char *literal; size_t literal_pos;
    bool root_started, root_done, failed, cancelled;
    bool truncate_long, text_trunc;
};

/* frame states: object key/end=0, colon=1, value=2, comma/end=3;
 * array value/end=0, comma/end=3. */
static bool emit(ml_json_stream_t *p, ml_json_event_type_t t, const char *text, size_t n,
                 bool key_event, bool truncated) {
    if (!p->fn) return true;
    const char *key = NULL;
    if (!key_event && p->depth && p->stack[p->depth-1].kind == C_OBJ)
        key = p->stack[p->depth-1].key_trunc ? "" : p->stack[p->depth-1].key;
    ml_json_event_t e = { t, p->depth, key, text, n, key_event, truncated };
    if (!p->fn(p->ctx, &e)) { p->cancelled = true; return false; }
    return true;
}
static bool value_allowed(const ml_json_stream_t *p) {
    if (!p->depth) return !p->root_started;
    const frame_t *f = &p->stack[p->depth-1];
    return f->kind == C_OBJ ? f->state == 2 : (f->state == 0 || f->state == 1);
}
static void complete_value(ml_json_stream_t *p) {
    if (!p->depth) { p->root_done = true; return; }
    frame_t *f = &p->stack[p->depth-1];
    f->state = 3;
    if (f->kind == C_OBJ) { f->key_len = 0; f->key_trunc = false; f->key[0] = '\0'; }
}
static bool utf8(ml_json_stream_t *p, uint32_t cp) {
    unsigned n = cp < 0x80 ? 1 : cp < 0x800 ? 2 : cp < 0x10000 ? 3 : 4;
    if (p->text_len + n > ML_JSON_STREAM_STRING_MAX) {
        if (p->truncate_long) { p->text_trunc = true; return true; }
        return false;
    }
    if (n == 1) p->text[p->text_len++] = (char)cp;
    else if (n == 2) { p->text[p->text_len++] = (char)(0xc0 | (cp >> 6)); p->text[p->text_len++] = (char)(0x80 | (cp & 63)); }
    else if (n == 3) { p->text[p->text_len++] = (char)(0xe0 | (cp >> 12)); p->text[p->text_len++] = (char)(0x80 | ((cp >> 6) & 63)); p->text[p->text_len++] = (char)(0x80 | (cp & 63)); }
    else { p->text[p->text_len++] = (char)(0xf0 | (cp >> 18)); p->text[p->text_len++] = (char)(0x80 | ((cp >> 12) & 63)); p->text[p->text_len++] = (char)(0x80 | ((cp >> 6) & 63)); p->text[p->text_len++] = (char)(0x80 | (cp & 63)); }
    return true;
}
static bool finish_string(ml_json_stream_t *p) {
    p->text[p->text_len] = 0;
    bool trunc = p->text_trunc;
    p->text_trunc = false;
    if (p->depth && p->stack[p->depth-1].kind == C_OBJ &&
        (p->stack[p->depth-1].state == 0 || p->stack[p->depth-1].state == 4)) {
        frame_t *f = &p->stack[p->depth-1];
        if (p->text_len > ML_JSON_STREAM_KEY_MAX) {
            if (!p->truncate_long) return false;
            memcpy(f->key, p->text, ML_JSON_STREAM_KEY_MAX);
            f->key[ML_JSON_STREAM_KEY_MAX] = '\0';
            f->key_len = ML_JSON_STREAM_KEY_MAX;
            f->key_trunc = true;
            trunc = true;
        } else {
            memcpy(f->key, p->text, p->text_len + 1);
            f->key_len = p->text_len;
            f->key_trunc = trunc;
        }
        f->state = 1;
        return emit(p, ML_JSON_EV_STRING, f->key, f->key_len, true, trunc);
    }
    if (!value_allowed(p)) return false;
    if (!emit(p, ML_JSON_EV_STRING, p->text, p->text_len, false, trunc)) return false;
    complete_value(p); return true;
}
static bool start_value(ml_json_stream_t *p, char c) {
    if (!value_allowed(p)) return false;
    if (!p->depth) p->root_started = true;
    if (c == '{' || c == '[') {
        if (p->depth >= ML_JSON_STREAM_DEPTH_MAX) return false;
        bool ok = emit(p, c == '{' ? ML_JSON_EV_OBJECT_BEGIN : ML_JSON_EV_ARRAY_BEGIN, NULL, 0, false, false);
        if (!ok) return false;
        frame_t *f = &p->stack[p->depth++]; memset(f, 0, sizeof(*f)); f->kind = c == '{' ? C_OBJ : C_ARR; return true;
    }
    if (c == '"') { p->lex = L_STRING; p->text_len = 0; p->escape = false; p->unicode_left = 0; p->text_trunc = false; return true; }
    if (c == 't' || c == 'f' || c == 'n') {
        p->literal = c == 't' ? "true" : c == 'f' ? "false" : "null"; p->literal_pos = 1; p->lex = L_LITERAL; return true;
    }
    if (c == '-' || (c >= '0' && c <= '9')) { p->text_len=0; p->text[p->text_len++]=c; p->text_trunc=false; p->lex=L_NUMBER; return true; }
    return false;
}
static bool close_container(ml_json_stream_t *p, char c) {
    if (!p->depth) return false;
    frame_t *f = &p->stack[p->depth-1];
    if ((c == '}' && f->kind != C_OBJ) || (c == ']' && f->kind != C_ARR)) return false;
    if (f->state != 0 && f->state != 3) return false;
    if (!emit(p, c == '}' ? ML_JSON_EV_OBJECT_END : ML_JSON_EV_ARRAY_END, NULL, 0, false, false)) return false;
    p->depth--; complete_value(p); return true;
}
static bool valid_number(const char *s, size_t n) {
    size_t i=0; if (i<n && s[i]=='-') i++;
    if (i==n) return false;
    if (s[i]=='0') i++; else { if(s[i]<'1'||s[i]>'9') return false; while(i<n&&s[i]>='0'&&s[i]<='9')i++; }
    if(i<n&&s[i]=='.'){ i++; size_t b=i; while(i<n&&s[i]>='0'&&s[i]<='9')i++; if(i==b)return false; }
    if(i<n&&(s[i]=='e'||s[i]=='E')){i++;if(i<n&&(s[i]=='+'||s[i]=='-'))i++;size_t b=i;while(i<n&&s[i]>='0'&&s[i]<='9')i++;if(i==b)return false;}
    return i==n;
}
static bool finish_number(ml_json_stream_t *p) {
    p->text[p->text_len] = 0;
    if (!p->text_trunc && !valid_number(p->text,p->text_len)) return false;
    bool trunc = p->text_trunc;
    p->text_trunc = false;
    if (!emit(p,ML_JSON_EV_NUMBER,p->text,p->text_len,false,trunc)) return false;
    p->lex=L_NONE; complete_value(p); return true;
}
ml_json_stream_t *ml_json_stream_create(ml_json_event_fn fn, void *ctx) {
    ml_json_stream_t *p = (ml_json_stream_t *)calloc(1,sizeof(*p)); if(p){p->fn=fn;p->ctx=ctx;} return p;
}
void ml_json_stream_reset(ml_json_stream_t *p) {
    if(p){
        ml_json_event_fn f=p->fn; void*c=p->ctx; bool tl=p->truncate_long;
        memset(p,0,sizeof(*p));
        p->fn=f; p->ctx=c; p->truncate_long=tl;
    }
}
void ml_json_stream_destroy(ml_json_stream_t *p) { free(p); }
void ml_json_stream_set_truncate_long(ml_json_stream_t *p, bool enable) { if(p) p->truncate_long = enable; }
size_t ml_json_stream_bytes_seen(const ml_json_stream_t *p) { return p ? p->seen : 0; }
size_t ml_json_stream_workspace_bytes(void) { return sizeof(ml_json_stream_t); }

ml_json_stream_result_t ml_json_stream_feed(ml_json_stream_t *p,const void *data,size_t len,bool final) {
    if(!p||(!data&&len)||p->failed)return ML_JSON_STREAM_INVALID;
    if(len > ML_JSON_STREAM_MESSAGE_MAX-p->seen){p->failed=true;return ML_JSON_STREAM_LIMIT;}
    const unsigned char *s=data; size_t i=0; p->seen+=len;
    while(i<len) {
        unsigned char c=s[i];
        if(p->lex==L_STRING) {
            i++;
            if(p->unicode_left){unsigned v;if(c>='0'&&c<='9')v=c-'0';else if(c>='a'&&c<='f')v=c-'a'+10;else if(c>='A'&&c<='F')v=c-'A'+10;else goto bad;p->unicode=(p->unicode<<4)|v;if(--p->unicode_left==0){uint32_t cp=p->unicode;if(cp>=0xd800&&cp<=0xdbff){p->high_surrogate=(uint16_t)cp;}else if(cp>=0xdc00&&cp<=0xdfff){if(!p->high_surrogate)goto bad;cp=0x10000+(((uint32_t)p->high_surrogate-0xd800)<<10)+(cp-0xdc00);p->high_surrogate=0;}else if(p->high_surrogate)goto bad;if(cp>=0xdc00&&cp<=0xdfff)goto bad;if(!utf8(p,cp))goto limit;}continue;}
            if(p->escape){p->escape=false;switch(c){case '"':case '\\':case '/':if(p->text_len>=ML_JSON_STREAM_STRING_MAX){if(!p->truncate_long)goto limit;p->text_trunc=true;}else p->text[p->text_len++]=(char)c;break;case 'b':case 'f':case 'n':case 'r':case 't':if(p->text_len>=ML_JSON_STREAM_STRING_MAX){if(!p->truncate_long)goto limit;p->text_trunc=true;}else p->text[p->text_len++]=(char)(c=='b'?'\b':c=='f'?'\f':c=='n'?'\n':c=='r'?'\r':'\t');break;case 'u':p->unicode=0;p->unicode_left=4;break;default:goto bad;}continue;}
            if(c=='\\'){p->escape=true;continue;} if(c=='"'){if(p->high_surrogate)goto bad;p->lex=L_NONE;if(!finish_string(p))goto bad;continue;} if(c<0x20)goto bad;if(p->text_len>=ML_JSON_STREAM_STRING_MAX){if(!p->truncate_long)goto limit;p->text_trunc=true;}else p->text[p->text_len++]=(char)c;continue;
        }
        if(p->lex==L_LITERAL){if(c!=(unsigned char)p->literal[p->literal_pos++])goto bad;i++;if(p->literal[p->literal_pos]==0){ml_json_event_type_t t=p->literal[0]=='t'?ML_JSON_EV_TRUE:p->literal[0]=='f'?ML_JSON_EV_FALSE:ML_JSON_EV_NULL;if(!emit(p,t,NULL,0,false,false))goto cancel;p->lex=L_NONE;complete_value(p);}continue;}
        if(p->lex==L_NUMBER){if((c>='0'&&c<='9')||c=='-'||c=='+'||c=='.'||c=='e'||c=='E'){if(p->text_len>=ML_JSON_STREAM_STRING_MAX){if(!p->truncate_long)goto limit;p->text_trunc=true;}else p->text[p->text_len++]=(char)c;i++;continue;}if(!finish_number(p))goto bad;continue;}
        if(c==' '||c=='\t'||c=='\r'||c=='\n'){i++;continue;}
        if(p->root_done)goto bad;
        if (p->depth) {
            frame_t *f = &p->stack[p->depth - 1];
            if (f->kind == C_OBJ) {
                if (f->state == 0 || f->state == 4) {
                    if (c == '}') { i++; if (!close_container(p, '}')) goto bad; continue; }
                    if (c != '"') goto bad;
                    p->lex = L_STRING; p->text_len = 0; p->escape = false;
                    p->unicode_left = 0; p->text_trunc = false; i++; continue;
                }
                if (f->state == 1) { if (c != ':') goto bad; f->state = 2; i++; continue; }
                if (f->state == 3) {
                    if (c == ',') { f->state = 4; i++; continue; }
                    if (c == '}') { i++; if (!close_container(p, '}')) goto bad; continue; }
                    goto bad;
                }
            } else if (f->state == 3) {
                if (c == ',') { f->state = 1; i++; continue; }
                if (c == ']') { i++; if (!close_container(p, ']')) goto bad; continue; }
                goto bad;
            } else if (c == ']' && f->state == 0) {
                i++; if (!close_container(p, ']')) goto bad; continue;
            }
        }
        if (!start_value(p, (char)c)) goto bad;
        i++;
    }
    if(p->lex==L_NUMBER && final && !finish_number(p))goto bad;
    if(final){if(p->lex!=L_NONE||p->depth||!p->root_done)return ML_JSON_STREAM_INCOMPLETE;return ML_JSON_STREAM_OK;}
    return ML_JSON_STREAM_OK;
bad:p->failed=true;return p->cancelled ? ML_JSON_STREAM_CANCELLED : ML_JSON_STREAM_INVALID;
limit:p->failed=true;return ML_JSON_STREAM_LIMIT;
cancel:p->failed=true;return ML_JSON_STREAM_CANCELLED;
}

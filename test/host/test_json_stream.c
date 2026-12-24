#include "ml_json_stream.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { unsigned objects, arrays, strings, numbers, booleans, nulls; size_t text_bytes; } stats_t;
static bool collect(void *ctx,const ml_json_event_t *e){stats_t*s=ctx;switch(e->type){case ML_JSON_EV_OBJECT_BEGIN:case ML_JSON_EV_OBJECT_END:s->objects++;break;case ML_JSON_EV_ARRAY_BEGIN:case ML_JSON_EV_ARRAY_END:s->arrays++;break;case ML_JSON_EV_STRING:s->strings++;s->text_bytes+=e->text_len;break;case ML_JSON_EV_NUMBER:s->numbers++;break;case ML_JSON_EV_TRUE:case ML_JSON_EV_FALSE:s->booleans++;break;case ML_JSON_EV_NULL:s->nulls++;break;}return true;}
static bool reject(void *ctx,const ml_json_event_t *e){(void)ctx;(void)e;return false;}
static ml_json_stream_result_t feed_chunks(const char *s,size_t n,size_t chunk){stats_t st={0};ml_json_stream_t*p=ml_json_stream_create(collect,&st);assert(p);size_t off=0;ml_json_stream_result_t r=0;while(off<n){size_t z=n-off<chunk?n-off:chunk;r=ml_json_stream_feed(p,s+off,z,off+z==n);if(r<0)break;off+=z;}if(n==0)r=ml_json_stream_feed(p,NULL,0,true);ml_json_stream_destroy(p);return r;}
static char *fixture(size_t target){const char*head="{\"Node\":{\"Name\":\"cyd\\u00e1\\\"node\",\"nested\":[1,{\"x\":true}]},\"Peers\":[";const char*tail="],\"PeersRemoved\":[42],\"PeersChangedPatch\":[{\"NodeID\":7,\"Online\":false}],\"DERPMap\":{\"Regions\":{\"1\":{\"RegionID\":1,\"Nodes\":[{\"Name\":\"derp1\"}]}}},\"PacketFilter\":[],\"unknown\":{\"ignored\":[null,3.5e-2]}}";size_t h=strlen(head),t=strlen(tail);char*out=malloc(target+64);assert(out);memcpy(out,head,h);size_t p=h;const char*x="{\"ID\":0,\"Name\":\"peer\"},";size_t z=strlen(x);while(p+t<target){memcpy(out+p,x,z);p+=z;}if(p>h&&out[p-1]==',')p--;memcpy(out+p,tail,t);p+=t;out[p]=0;return out;}
int main(void){
 assert(ml_json_stream_workspace_bytes() < 12u*1024u);
 const char*small="{\"Node\":{\"n\":1,\"v\":[true,null,{\"s\":\"a\\\\b\\\"c\\u00e9\"}]},\"u\":\"x\"}";
 assert(feed_chunks(small,strlen(small),1)==ML_JSON_STREAM_OK);
 assert(feed_chunks(small,strlen(small),7)==ML_JSON_STREAM_OK);
 /* Arbitrary deterministic split points across each complete control fixture. */
 const size_t sizes[]={28000,64000,128000};for(size_t q=0;q<sizeof(sizes)/sizeof(sizes[0]);q++){size_t size=sizes[q];char*f=fixture(size);size_t n=strlen(f);assert(n>=size);if(q==0)assert(feed_chunks(f,n,1)==ML_JSON_STREAM_OK);for(size_t k=1;k<31;k++){size_t c=(n*k)/31;if(!c)c=1;assert(feed_chunks(f,n,c)==ML_JSON_STREAM_OK);}free(f);}
 const char*bad[]={"{", "{\"a\":1", "[1,]", "{\"a\":\"\\q\"}", "{\"x\":01}", "true false"};for(size_t i=0;i<sizeof(bad)/sizeof(bad[0]);i++)assert(feed_chunks(bad[i],strlen(bad[i]),1)<0);
 char deep[256];size_t p=0;for(unsigned i=0;i<ML_JSON_STREAM_DEPTH_MAX+1u;i++)deep[p++]='[';deep[p++]='0';for(unsigned i=0;i<ML_JSON_STREAM_DEPTH_MAX+1u;i++)deep[p++]=']';deep[p]=0;assert(feed_chunks(deep,p,p)<0);
 char *longstr=malloc(ML_JSON_STREAM_STRING_MAX+10);assert(longstr);longstr[0]='"';memset(longstr+1,'x',ML_JSON_STREAM_STRING_MAX+1);longstr[ML_JSON_STREAM_STRING_MAX+2]='"';assert(feed_chunks(longstr,ML_JSON_STREAM_STRING_MAX+3,37)==ML_JSON_STREAM_LIMIT);free(longstr);
 ml_json_stream_t *cancelled=ml_json_stream_create(reject,NULL);assert(cancelled);assert(ml_json_stream_feed(cancelled,"{}",2,true)==ML_JSON_STREAM_CANCELLED);ml_json_stream_destroy(cancelled);
 puts("json_stream: fragmentation, nesting, escapes, large frames, truncation and limits PASS");return 0;
}

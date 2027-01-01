/* Phones: the game keeps a dozen fixed places for its large textures and copies other pictures into them all the time, two
 * or three a frame in a match, mostly ones it showed a moment ago. Each finished texture is kept here under its content, and
 * a place that changes back to something known just uses that one: nothing to decode, upload or copy. A match needs the same
 * format, size and sampler fields and the same bytes, all of them compared. RECOMP_GL_TEXTURE_KEEP=<MB>, 0 off. */
typedef struct { Nv2aTexture key;size_t span;uint64_t hash,used;unsigned char *bytes;GLuint tex; } Kept;
static Kept kept[512];static size_t kept_bytes;static uint64_t kept_clock,kept_hits,kept_misses;
static size_t kept_budget(void)
{
    static long mb=-1;
    if(mb<0){const char *v=getenv("RECOMP_GL_TEXTURE_KEEP");
#ifdef HITZ_GLES
        mb=v?atol(v):40;
#else
        mb=v?atol(v):0;
#endif
        if(mb<0||mb>256)mb=0;}
    return (size_t)mb<<20;
}
static void kept_drop(Kept *c)
{
    for(int i=0;i<1024;i++)if(textures[i].kept==c->tex){textures[i].kept=0;textures[i].valid=0;}
    glDeleteTextures(1,&c->tex);for(int k=0;k<4;k++)bound_textures[k]=~0u;
    kept_bytes-=c->span;free(c->bytes);memset(c,0,sizeof *c);
}
/* The texture with this content, or an empty one to fill (*fill=1). 0: not kept, the caller does as always. */
static GLuint kept_get(const Nv2aTexture *t,const unsigned char *raw,size_t span,int *fill)
{
    *fill=0;if(!kept_budget()||!span||span>(1u<<20))return 0;
    uint64_t h=texture_memory_hash(raw,span);Nv2aTexture k=*t;k.offset=0;Kept *c=NULL,*room=NULL;
    for(int i=0;i<512;i++){c=&kept[i];
        if(!c->tex){if(!room||room->tex)room=c;continue;}
        if(c->hash==h&&c->span==span&&!memcmp(&c->key,&k,sizeof k)&&!memcmp(c->bytes,raw,span)){c->used=++kept_clock;kept_hits++;return c->tex;}
        if(!room||(room->tex&&c->used<room->used))room=c;}
    if(room->tex)kept_drop(room);
    while(kept_bytes+span>kept_budget()){Kept *o=NULL;for(int i=0;i<512;i++)if(kept[i].tex&&(!o||kept[i].used<o->used))o=&kept[i];if(!o)break;kept_drop(o);}
    unsigned char *b=malloc(span);if(!b)return 0;
    memcpy(b,raw,span);glGenTextures(1,&room->tex);room->key=k;room->span=span;room->hash=h;room->used=++kept_clock;room->bytes=b;kept_bytes+=span;kept_misses++;
    *fill=1;return room->tex;
}
/* A texture that stayed the same for a long time is looked at one part in eight at a time, another part at each look. Loading
 * another picture into its place shows in any part; a change to a corner of it can show up to seven looks later. */
#define CALM_AFTER 90
static int calm_differs(const unsigned char *a,const unsigned char *b,size_t n,unsigned look)
{
    for(size_t o=(look&7u)*128u;o<n;o+=1024)if(memcmp(a+o,b+o,n-o<128?n-o:128))return 1;
    return 0;
}
static int calm_on(void)
{
    static int on=-1;
    if(on<0){const char *v=getenv("RECOMP_GL_TEXTURE_CALM");
#ifdef HITZ_GLES
        on=v?atoi(v)!=0:1;
#else
        on=v?atoi(v)!=0:0;
#endif
    }
    return on;
}

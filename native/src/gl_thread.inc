/* The graphics thread (RECOMP_GFX_THREAD: 1 on, 0 off; off unless set; the Android app sets it with four or more fast cores).
 * The executor reads the push buffer and packs vertices; the OpenGL calls of the same frame run on a thread of their
 * own. One ring of records between the two. A record holds all a draw reads except texture memory, which the replay
 * reads: the title may only change a texture after a signal that its drawing is done, so those signals wait for the
 * replay. A fence's value is written by this thread, in its turn; everything else that tells the title something calls
 * nv2a_gpu_flush_pending(), which returns when the ring is empty. */
#include <pthread.h>
enum { GT_PAD, GT_CLEAR, GT_DRAW, GT_FLIP, GT_BLIT, GT_STORE, GT_CALL, GT_RING, GT_RING_WAIT };
#define GT_BYTES (8u<<20)
#define GT_AL(n) (((n)+15u)&~(size_t)15u)
typedef struct {uint32_t type,size;uint64_t pad;} GtHdr;
typedef struct {GtHdr h;Nv2aSurface s;Nv2aRenderState rs;uint32_t flags,argb,zs,format;} GtClear;
typedef struct {GtHdr h;uint32_t a,b,c,d;} GtArgs;
typedef struct {GtHdr h;volatile uint32_t *at;uint32_t value;} GtStore;
typedef struct {GtHdr h;void (*fn)(void *);void *arg;} GtCall;
typedef struct {
    GtHdr h;Nv2aSurface s;Nv2aRenderState rs;Nv2aTexture tex;Nv2aBatchExt x;Nv2aCombiner rc;
    uint32_t count,has_tex,has_x,has_rc,has_gpu,verts,ext,format,sync,in_ring;GLuint vs;float wide,clear;
    unsigned char gpu[sizeof(Nv2aGpuVs)-offsetof(Nv2aGpuVs,nslots)];      /* all but the program: `vs` is its shader */
} GtDraw;
static uint8_t *gt_buf;static uint64_t gt_head,gt_tail,gt_want;            /* bytes since the start; where a sleeping executor waits for */
static int gt_cons_sleeps,gt_prod_sleeps,gt_pending;
static pthread_mutex_t gt_lock=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t gt_data=PTHREAD_COND_INITIALIZER,gt_done=PTHREAD_COND_INITIALIZER;
static unsigned gt_ring_waits;
static uint64_t gt_drains,gt_drain_ns,gt_full_ns;static int gt_stats;

static inline void gt_relax(void)
{
#if defined(__aarch64__)
    __asm__ __volatile__("yield");
#else
    __asm__ __volatile__("pause");
#endif
}
static uint64_t gt_now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000000000ull+(uint64_t)t.tv_nsec;}
static void gt_nap(pthread_cond_t *c)                                      /* gt_lock held; a lost wake costs 1 ms */
{
    struct timespec t;clock_gettime(CLOCK_REALTIME,&t);t.tv_nsec+=1000000;if(t.tv_nsec>=1000000000){t.tv_nsec-=1000000000;t.tv_sec++;}
    pthread_cond_timedwait(c,&gt_lock,&t);
}
static void gt_wake(void)
{
    gt_pending=0;__atomic_thread_fence(__ATOMIC_SEQ_CST);
    if(__atomic_load_n(&gt_cons_sleeps,__ATOMIC_RELAXED)){pthread_mutex_lock(&gt_lock);pthread_cond_signal(&gt_data);pthread_mutex_unlock(&gt_lock);}
}
/* The executor's side: until the replay has come to `to`. */
static void gt_reach(uint64_t to)
{
    if(__atomic_load_n(&gt_tail,__ATOMIC_ACQUIRE)>=to)return;
    gt_wake();
    for(int i=0;i<4000;i++){if(__atomic_load_n(&gt_tail,__ATOMIC_ACQUIRE)>=to)return;gt_relax();}
    pthread_mutex_lock(&gt_lock);__atomic_store_n(&gt_want,to,__ATOMIC_RELAXED);__atomic_store_n(&gt_prod_sleeps,1,__ATOMIC_SEQ_CST);
    while(__atomic_load_n(&gt_tail,__ATOMIC_ACQUIRE)<to)gt_nap(&gt_done);
    __atomic_store_n(&gt_prod_sleeps,0,__ATOMIC_RELAXED);pthread_mutex_unlock(&gt_lock);
}
static void *gt_reserve(uint32_t type,size_t n)
{
    n=GT_AL(n);size_t off=(size_t)(gt_head%GT_BYTES),pad=off+n>GT_BYTES?GT_BYTES-off:0;
    if(gt_head+pad+n-__atomic_load_n(&gt_tail,__ATOMIC_ACQUIRE)>GT_BYTES){
        uint64_t t0=gt_stats?gt_now():0;gt_reach(gt_head+pad+n-GT_BYTES);if(gt_stats)gt_full_ns+=gt_now()-t0;}
    if(pad){GtHdr *p=(GtHdr *)(gt_buf+off);p->type=GT_PAD;p->size=(uint32_t)pad;__atomic_store_n(&gt_head,gt_head+pad,__ATOMIC_RELEASE);off=0;}
    GtHdr *h=(GtHdr *)(gt_buf+off);h->type=type;h->size=(uint32_t)n;return h;
}
static void gt_commit(const void *r,int now)
{
    __atomic_store_n(&gt_head,gt_head+((const GtHdr *)r)->size,__ATOMIC_RELEASE);
    if(now||++gt_pending>=6)gt_wake();
}
static void gt_drain(void)
{
    if(__atomic_load_n(&gt_tail,__ATOMIC_ACQUIRE)>=gt_head)return;
    uint64_t t0=gt_stats?gt_now():0;gt_reach(gt_head);
    if(gt_stats){gt_drains++;gt_drain_ns+=gt_now()-t0;}
}
static void gt_call(void (*fn)(void *),void *arg)
{
    GtCall *r=gt_reserve(GT_CALL,sizeof *r);r->fn=fn;r->arg=arg;gt_commit(r,1);gt_drain();
}

static int gt_store(volatile uint32_t *at,uint32_t value)                  /* a fence's release, after all before it */
{
    if(__atomic_load_n(&gt_tail,__ATOMIC_ACQUIRE)>=gt_head)return 0;       /* nothing under way: the executor writes it */
    GtStore *r=gt_reserve(GT_STORE,sizeof *r);r->at=at;r->value=value;gt_commit(r,1);return 1;
}
static void gt_clear(const Nv2aSurface *s,const Nv2aRenderState *rs,uint32_t flags,uint32_t argb,uint32_t zs)
{
    GtClear *r=gt_reserve(GT_CLEAR,sizeof *r);r->s=*s;r->rs=*rs;r->flags=flags;r->argb=argb;r->zs=zs;
    r->format=nv2a_pbx_surface_color_format();gt_commit(r,0);
}
static void gt_blit(uint32_t a,uint32_t b,uint32_t c,uint32_t d)
{
    GtArgs *r=gt_reserve(GT_BLIT,sizeof *r);r->a=a;r->b=b;r->c=c;r->d=d;gt_commit(r,0);
}
static void gt_flip(void)
{
    GtHdr *r=gt_reserve(GT_FLIP,sizeof *r);gt_commit(r,1);gt_drain();
    if(gt_stats){static unsigned n;if(++n%600==0){
        fprintf(stderr,"[GL-THREAD] a frame: %.1f waits, %.2f ms in them (flip included), %.2f ms ring full\n",gt_drains/600.,gt_drain_ns/6e8,gt_full_ns/6e8);
#ifdef HITZ_GLES
        fprintf(stderr,"[GL-THREAD] waited %u times for a part of the vertex ring\n",gt_ring_waits);gt_ring_waits=0;
#endif
        gt_drains=gt_drain_ns=gt_full_ns=0;}}
}
/* The shaders known are a table that grows only inside gt_call, so the executor may look through it. */
typedef struct {const Nv2aGpuVs *e;GLuint shader;} GtProbe;
static void gt_probe_fn(void *p){GtProbe *q=p;q->shader=gpu_vertex_shader(q->e);}
static GLuint gt_shader(const Nv2aGpuVs *e)
{
    static unsigned last;
    for(unsigned k=0;k<=vertex_program_count;k++){unsigned i=k?k-1:last;if(i>=vertex_program_count)continue;
        const GlVertexProgram *v=&vertex_programs[i];
        if(v->fixed==e->fixed_function&&(v->fixed||(v->hash==e->hash&&v->nslots==e->nslots&&!memcmp(v->prog,e->prog,e->nslots*16)))){last=i;return v->shader;}
    }
    GtProbe q={e,0};gt_call(gt_probe_fn,&q);return q.shader;
}

#ifdef HITZ_GLES
/* The vertex ring from two threads: the executor fills chunks (es_ring.chunk, .used), the replay sets each full one's
 * fence and waits for the one the executor wants next. */
static int gt_ring_busy[32];
static void gt_ring_init(void *p){(void)p;if(!es_ring.buffer)es_ring_init();}
static uint8_t *gt_room(size_t n)
{
    if(!es_ring.buffer)gt_call(gt_ring_init,NULL);
    size_t bytes=es_ring_size(n);
    if(!es_ring.mapped||bytes>es_ring.chunk_bytes)return NULL;
    if(es_ring.used+bytes>es_ring.chunk_bytes){
        unsigned c=es_ring.chunk;__atomic_store_n(&gt_ring_busy[c],1,__ATOMIC_RELAXED);
        GtArgs *r=gt_reserve(GT_RING,sizeof *r);r->a=c;gt_commit(r,0);
        es_ring.chunk=c=(c+1)%es_ring.chunks;es_ring.used=0;
        if(__atomic_load_n(&gt_ring_busy[c],__ATOMIC_ACQUIRE)){
            r=gt_reserve(GT_RING_WAIT,sizeof *r);r->a=c;gt_commit(r,1);gt_drain();}
    }
    return es_ring.mapped+es_ring.chunk*es_ring.chunk_bytes+es_ring.used;
}
static void gt_ring_done(unsigned c,int wait)
{
    GLsync f=es_ring.fence[c];if(!f)return;
    GLenum r=glClientWaitSync(f,wait?GL_SYNC_FLUSH_COMMANDS_BIT:0,wait?1000000:0);
    while(wait&&r==GL_TIMEOUT_EXPIRED)r=glClientWaitSync(f,GL_SYNC_FLUSH_COMMANDS_BIT,1000000);
    if(r==GL_TIMEOUT_EXPIRED)return;
    if(r==GL_WAIT_FAILED)glFinish();
    glDeleteSync(f);es_ring.fence[c]=NULL;__atomic_store_n(&gt_ring_busy[c],0,__ATOMIC_RELEASE);
}
static unsigned gt_ring_last;
static void gt_ring_full(unsigned c)
{
    gt_ring_last=c;
    es_ring.fence[c]=glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE,0);
    if(!es_ring.fence[c]){glFinish();__atomic_store_n(&gt_ring_busy[c],0,__ATOMIC_RELEASE);}
}
/* After a picture: which chunks the GPU is through with. Not during one: asking can cut a pass in two, and a phone's
 * GPU then writes the whole target out and reads it back. */
static void gt_ring_poll(void)
{
    for(unsigned k=1;k<=es_ring.chunks;k++){unsigned i=(gt_ring_last+k)%es_ring.chunks;if(!es_ring.fence[i])continue;gt_ring_done(i,0);if(es_ring.fence[i])break;}
}
#endif

static void gt_place(void)
{
#ifdef HITZ_GLES
    extern void hitz_android_place_self(void);hitz_android_place_self();
#endif
}
static void gt_draw(const Nv2aSurface *s,const Nv2aBatch *b)
{
    if(!b||!b->count)return;
    const Nv2aBatchExt *x=(nv2a_pbx_current)();const Nv2aGpuVs *g=x?x->gpu:NULL;
    if(!g&&!b->vertices)fatal("unavailable vertex program");
    {static int placed;if(!placed){placed=1;gt_place();}}
    GLuint vs=0;if(g&&!(vs=gt_shader(g)))fatal("unavailable vertex program");   /* may wait: before the record is begun */
    int in_ring=0;
#ifdef HITZ_GLES
    if(g&&es_ring.mapped&&g->block==es_ring.mapped+es_ring.chunk*es_ring.chunk_bytes+es_ring.used)in_ring=1;
#endif
    size_t vb=g?0:GT_AL((size_t)b->count*sizeof(Nv2aVertex)),eb=!g&&x&&x->ext?GT_AL((size_t)b->count*sizeof(Nv2aVertexExt)):0;
    size_t bb=g&&!in_ring?GT_AL(g->block_bytes):0;
    if(vb+eb+bb+sizeof(GtDraw)+64>GT_BYTES/2)fatal("a draw too large for the graphics thread");
    GtDraw *r=gt_reserve(GT_DRAW,GT_AL(sizeof *r)+vb+eb+bb);uint8_t *p=(uint8_t *)r+GT_AL(sizeof *r);
    r->s=*s;r->rs=*b->state;r->count=b->count;r->format=nv2a_pbx_surface_color_format();
    r->wide=nhl_wide_squeeze;r->clear=nhl_wide_warp?nhl_wide_warp_value():nhl_ice_clear;
    r->sync=&nv2a_gpu_sync_count?nv2a_gpu_sync_count:0;
    if((r->has_tex=b->texture!=NULL))r->tex=*b->texture;
    r->has_rc=r->has_gpu=0;
    if((r->has_x=x!=NULL)){r->x=*x;if(x->rc){r->rc=*x->rc;r->has_rc=1;}}
    r->verts=vb!=0;r->ext=eb!=0;r->in_ring=(uint32_t)in_ring;r->vs=vs;
    if(vb){memcpy(p,b->vertices,(size_t)b->count*sizeof(Nv2aVertex));p+=vb;}
    if(eb){memcpy(p,x->ext,(size_t)b->count*sizeof(Nv2aVertexExt));p+=eb;}
    if(g){r->has_gpu=1;memcpy(r->gpu,&g->nslots,sizeof r->gpu);if(bb)memcpy(p,g->block,g->block_bytes);}
#ifdef HITZ_GLES
    if(in_ring)es_ring.used+=es_ring_size(g->block_bytes);
#endif
    gt_commit(r,0);
}

static void gt_replay_draw(GtDraw *r)
{
    static Nv2aGpuVs g;Nv2aBatch b;memset(&b,0,sizeof b);uint8_t *p=(uint8_t *)r+GT_AL(sizeof *r);
    rp.format=r->format;rp.sync=r->sync;rp.wide=r->wide;rp.clear=r->clear;rp.vs=r->vs;rp.in_ring=(int)r->in_ring;
    b.count=r->count;b.state=&r->rs;b.texture=r->has_tex?&r->tex:NULL;
    if(r->verts){b.vertices=(const Nv2aVertex *)p;p+=GT_AL((size_t)r->count*sizeof(Nv2aVertex));}
    if(r->has_x){r->x.ext=NULL;r->x.rc=r->has_rc?&r->rc:NULL;r->x.gpu=NULL;
        if(r->ext){r->x.ext=(const Nv2aVertexExt *)p;p+=GT_AL((size_t)r->count*sizeof(Nv2aVertexExt));}
        if(r->has_gpu){memcpy(&g.nslots,r->gpu,sizeof r->gpu);if(!r->in_ring)g.block=p;g.verify=0;g.verify_out=NULL;g.verify_count=NULL;r->x.gpu=&g;}
        rp.x=&r->x;
    }else rp.x=NULL;
    draw(&r->s,&b);rp.x=NULL;
}
static void *gt_main(void *unused)
{
    (void)unused;rp.on=1;
    for(int spin=0;;){
        uint64_t at=gt_tail;
        if(at==__atomic_load_n(&gt_head,__ATOMIC_ACQUIRE)){
            if(++spin<2000){gt_relax();continue;}
            pthread_mutex_lock(&gt_lock);__atomic_store_n(&gt_cons_sleeps,1,__ATOMIC_SEQ_CST);
            __atomic_thread_fence(__ATOMIC_SEQ_CST);
            if(at==__atomic_load_n(&gt_head,__ATOMIC_ACQUIRE))gt_nap(&gt_data);
            __atomic_store_n(&gt_cons_sleeps,0,__ATOMIC_RELAXED);pthread_mutex_unlock(&gt_lock);spin=0;continue;
        }
        spin=0;GtHdr *h=(GtHdr *)(gt_buf+at%GT_BYTES);
        switch(h->type){
        case GT_CLEAR:{GtClear *c=(GtClear *)h;rp.format=c->format;clear(&c->s,&c->rs,c->flags,c->argb,c->zs);}break;
        case GT_DRAW:gt_replay_draw((GtDraw *)h);break;
        case GT_FLIP:flip();
#ifdef HITZ_GLES
            if(es_ring.chunks)gt_ring_poll();
#endif
            break;
        case GT_BLIT:{GtArgs *c=(GtArgs *)h;blit(c->a,c->b,c->c,c->d);}break;
        case GT_STORE:{GtStore *c=(GtStore *)h;__atomic_store_n(c->at,c->value,__ATOMIC_RELEASE);}break;
        case GT_CALL:{GtCall *c=(GtCall *)h;c->fn(c->arg);}break;
#ifdef HITZ_GLES
        case GT_RING:gt_ring_full(((GtArgs *)h)->a);break;
        case GT_RING_WAIT:gt_ring_waits++;gt_ring_done(((GtArgs *)h)->a,1);break;
#endif
        default:break;
        }
        __atomic_store_n(&gt_tail,at+h->size,__ATOMIC_SEQ_CST);
        if(__atomic_load_n(&gt_prod_sleeps,__ATOMIC_SEQ_CST)&&at+h->size>=__atomic_load_n(&gt_want,__ATOMIC_RELAXED)){pthread_mutex_lock(&gt_lock);pthread_cond_signal(&gt_done);pthread_mutex_unlock(&gt_lock);}
    }
    return NULL;
}
static void gt_idle_fn(void *p){(void)p;ov_net_idle();}
static void gt_idle(void)
{
    static Uint32 last;if(!netplay_on())return;
    Uint32 now=(Uint32)SDL_GetTicks();if(now-last<30)return;
    last=now;gt_call(gt_idle_fn,NULL);
}
static const Nv2aBackend gt_backend={gt_clear,gt_draw,gt_flip};
static int gt_start(void)
{
    const char *v=getenv("RECOMP_GFX_THREAD");
    if(!v||!atoi(v)||getenv("RECOMP_GPUVS_VERIFY"))return 0;
    gt_buf=malloc(GT_BYTES+16);if(!gt_buf)return 0;
    gt_buf+=(16-((uintptr_t)gt_buf&15))&15;gt_stats=getenv("RECOMP_PERF_LOG")!=NULL;
    pthread_t t;gt_on=1;if(pthread_create(&t,NULL,gt_main,NULL)){gt_on=0;return 0;}
    pthread_detach(t);fprintf(stderr,"[GL-THREAD] drawing has a thread of its own\n");return 1;
}

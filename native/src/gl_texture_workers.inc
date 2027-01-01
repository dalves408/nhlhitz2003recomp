/* JOJO item 2: render-side worker pool for texture snapshot comparisons.
 * RECOMP_GL_WORKERS=N (0 = off, default). Workers only compare memory;
 * every GL call and all cache state stay on the render thread, and the
 * render thread waits for all chunks before using the result. */
#include <pthread.h>
#include <stdatomic.h>
#include <sched.h>
#define CW_MAX 8
#ifdef __aarch64__
#define HITZ_CPU_PAUSE() __asm__ volatile("yield")
#else
#define HITZ_CPU_PAUSE() __builtin_ia32_pause()
#endif
/* The render thread takes pieces itself from the start, so a helper that is slow to wake costs nothing: what it did not
 * take is done already. cw_state holds the job's number (high half) and the next piece (low half); a piece belongs to
 * whoever moves it on, and the job's addresses stay valid until every piece taken is finished. */
#include <linux/futex.h>
#include <sys/syscall.h>
#include <unistd.h>
#define CW_PIECE 32768u
static int cw_n=-1;static size_t cw_min=131072;
static const unsigned char *cw_a,*cw_b;static size_t cw_len;static uint32_t cw_pieces;
static _Atomic uint64_t cw_state;static atomic_uint cw_done,cw_sleepers;static atomic_int cw_diff;static atomic_uint cw_gen;
static uint64_t cw_jobs;
static int cw_take(void)
{
    uint64_t s=atomic_load_explicit(&cw_state,memory_order_acquire);
    for(;;){
        uint32_t k=(uint32_t)s;const unsigned char *a=cw_a,*b=cw_b;size_t len=cw_len,o=(size_t)k*CW_PIECE;
        if(k>=cw_pieces)return 0;
        if(!atomic_compare_exchange_weak_explicit(&cw_state,&s,s+1,memory_order_acq_rel,memory_order_acquire))continue;
        if(!atomic_load_explicit(&cw_diff,memory_order_relaxed)&&memcmp(a+o,b+o,len-o<CW_PIECE?len-o:CW_PIECE))atomic_store(&cw_diff,1);
        atomic_fetch_add_explicit(&cw_done,1,memory_order_release);return 1;
    }
}
static void *cw_main(void *arg){unsigned seen=0;(void)arg;
    for(;;){unsigned g,spins=0;
        while((g=atomic_load_explicit(&cw_gen,memory_order_acquire))==seen){
            if(++spins<2048){HITZ_CPU_PAUSE();continue;}
            atomic_fetch_add(&cw_sleepers,1);syscall(SYS_futex,&cw_gen,FUTEX_WAIT_PRIVATE,seen,NULL,NULL,0);atomic_fetch_sub(&cw_sleepers,1);}
        seen=g;while(cw_take());}
    return NULL;}
static void cw_init(void){if(cw_n>=0)return;const char *v=getenv("RECOMP_GL_WORKERS");cw_n=v?atoi(v):0;if(cw_n<0)cw_n=0;if(cw_n>CW_MAX)cw_n=CW_MAX;
    const char *m=getenv("RECOMP_GL_WORKERS_MIN");if(m&&atoi(m)>0)cw_min=(size_t)atoi(m);
    for(int i=0;i<cw_n;i++){pthread_t th;if(pthread_create(&th,NULL,cw_main,(void*)(intptr_t)i)){cw_n=i;break;}
#ifdef HITZ_GLES
        {extern void hitz_android_slow_cores(pthread_t);hitz_android_slow_cores(th);}
#endif
        pthread_detach(th);}
    if(cw_n)fprintf(stderr,"[GL] texture compare workers=%d min=%zu\n",cw_n,cw_min);}
static int cw_memcmp(const void *a,const void *b,size_t n){cw_init();
    if(!cw_n||n<cw_min)return memcmp(a,b,n)!=0;
    /* No piece of the old job can be taken while this is written: its next piece is past its end. */
    uint32_t pieces=(uint32_t)((n+CW_PIECE-1)/CW_PIECE);
    atomic_store_explicit(&cw_state,((uint64_t)atomic_load(&cw_gen)+1)<<32|0xffffffffu,memory_order_seq_cst);
    cw_a=a;cw_b=b;cw_len=n;cw_pieces=pieces;atomic_store(&cw_diff,0);atomic_store(&cw_done,0);
    atomic_store_explicit(&cw_state,((uint64_t)atomic_load(&cw_gen)+1)<<32,memory_order_seq_cst);
    atomic_fetch_add(&cw_gen,1);
    if(atomic_load(&cw_sleepers))syscall(SYS_futex,&cw_gen,FUTEX_WAKE_PRIVATE,CW_MAX,NULL,NULL,0);
    while(cw_take());
    while(atomic_load_explicit(&cw_done,memory_order_acquire)<pieces)HITZ_CPU_PAUSE();
    cw_jobs++;return atomic_load(&cw_diff);}

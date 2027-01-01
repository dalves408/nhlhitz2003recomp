/* RECOMP_PERF_LOG: what the GPU needed for a picture (a time query from one to the next, read a few pictures later). */
static void gpu_time_frame(void)
{
    static int on=-1;static GLuint q[6];static unsigned at,n,got;static double sum,most;static unsigned passes;
    static void (*get)(GLuint,GLenum,uint64_t *);
    if(on<0){on=0;
        if(getenv("RECOMP_PERF_LOG")&&(epoxy_has_gl_extension("GL_EXT_disjoint_timer_query")||epoxy_has_gl_extension("GL_ARB_timer_query"))){
            get=(void (*)(GLuint,GLenum,uint64_t *))SDL_GL_GetProcAddress("glGetQueryObjectui64vEXT");
            if(!get)get=(void (*)(GLuint,GLenum,uint64_t *))SDL_GL_GetProcAddress("glGetQueryObjectui64v");
            if(get){on=1;glGenQueries(6,q);glBeginQuery(0x88BF,q[0]);}}
        return;}
    passes+=passes_made;passes_made=0;n++;
    if(on){
        glEndQuery(0x88BF);at=(at+1)%6;
        if(n>=6){GLuint ready=0;glGetQueryObjectuiv(q[at],0x8867,&ready);
            if(ready){uint64_t ns=0;get(q[at],0x8866,&ns);if(ns<1000000000u){double ms=(double)ns/1e6;sum+=ms;got++;if(ms>most)most=ms;}}}
        glBeginQuery(0x88BF,q[at]);
    }
    if(got>=300){fprintf(stderr,"[GL-GPU] a picture: %.2f ms on average, %.2f at most, %.1f passes\n",sum/got,most,(double)passes/got);sum=most=0;got=passes=0;}
}

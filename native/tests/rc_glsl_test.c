/* The written-out pixel programs (src/gl_rc_glsl.inc) against the interpreter they replace (src/shaders/nv2a.frag), on
 * whatever OpenGL ES driver is here: random combiner setups, or the real ones from a RECOMP_GL_SHADER_PREWARM file.
 *   rc_glsl_test <nv2a.frag> [prewarm file|-] [random setups] [1: time them] */
#include <EGL/egl.h>
#include <GLES3/gl32.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../src/gl_rc_glsl.inc"
enum { W=128,H=128 };
static uint32_t seed=12345;
static uint32_t rnd(void){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
static const char *es_head="#version 320 es\n#define HITZ_GLES 1\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n";
static GLuint shader(GLenum kind,const char *src)
{
    const char *p[2]={es_head,strchr(src,'\n')+1};GLuint s=glCreateShader(kind);GLint ok;
    glShaderSource(s,2,p,NULL);glCompileShader(s);glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
    if(!ok){char log[4096];glGetShaderInfoLog(s,sizeof log,NULL,log);printf("compile: %s\n%s\n",log,src);exit(1);}
    return s;
}
static GLuint program(GLuint vs,const char *src)
{
    GLuint p=glCreateProgram(),f=shader(GL_FRAGMENT_SHADER,src);GLint ok;
    glAttachShader(p,vs);glAttachShader(p,f);glLinkProgram(p);glGetProgramiv(p,GL_LINK_STATUS,&ok);
    if(!ok){char log[4096];glGetProgramInfoLog(p,sizeof log,NULL,log);printf("link: %s\n",log);exit(1);}
    glDeleteShader(f);glUseProgram(p);
    for(int i=0;i<4;i++){char n[8];snprintf(n,sizeof n,"tx%d",i);glUniform1i(glGetUniformLocation(p,n),i);}
    return p;
}
static void uniforms(GLuint p,const uint32_t *k,const uint32_t *c)
{
    uint32_t stg[16][4]={{0}};float uvs[4][4],fog[4]={.3f,.6f,.8f,1};
    glUseProgram(p);
    for(int i=0;i<8;i++){memcpy(stg[2*i],k+4+4*i,16);stg[2*i+1][0]=c[2*i];stg[2*i+1][1]=c[2*i+1];}
    for(int i=0;i<4;i++){uvs[i][0]=uvs[i][1]=1;uvs[i][2]=1;uvs[i][3]=0;}
    glUniform4uiv(glGetUniformLocation(p,"stg"),16,&stg[0][0]);
    glUniform4ui(glGetUniformLocation(p,"hdr"),k[0],k[1],k[2],k[3]);
    glUniform4ui(glGetUniformLocation(p,"hdr2"),c[16],c[17],c[18],1);
    glUniform4fv(glGetUniformLocation(p,"uvs"),4,&uvs[0][0]);glUniform4fv(glGetUniformLocation(p,"fogc"),1,fog);
    glUniform1ui(glGetUniformLocation(p,"atest"),(k[36]&RCV_ATEST)!=0);glUniform1ui(glGetUniformLocation(p,"afunc"),k[36]&RCV_AFUNC);
    glUniform1ui(glGetUniformLocation(p,"use_rc"),!(k[36]&RCV_PLAIN));glUniform1f(glGetUniformLocation(p,"aref"),(float)(c[19]&255));
    glUniform1f(glGetUniformLocation(p,"iceclear"),k[36]&RCV_WARP?(c[20]&1?-.75f:-1.75f):k[36]&RCV_CLEAR?.35f:0.f);
}
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e3+t.tv_nsec/1e6;}
static double timed(GLuint p)
{
    double best=1e9;uint8_t px[4];glUseProgram(p);
    for(int r=0;r<3;r++){glFinish();double t=now();for(int i=0;i<20;i++)glDrawArrays(GL_TRIANGLES,0,3);glReadPixels(0,0,1,1,GL_RGBA,GL_UNSIGNED_BYTE,px);t=now()-t;if(t<best)best=t;}
    return best/20;
}
int main(int argc,char **argv)
{
    static uint8_t a[W*H*4],b[W*H*4];static uint32_t keys[1024][37];int nkeys=0,real=0,random=argc>3?atoi(argv[3]):300,timing=argc>4&&atoi(argv[4]);
    EGLDisplay d=eglGetDisplay(EGL_DEFAULT_DISPLAY);EGLConfig cfg;EGLint n=0;
    const EGLint want[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT,EGL_RED_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};
    const EGLint ctx[]={EGL_CONTEXT_MAJOR_VERSION,3,EGL_CONTEXT_MINOR_VERSION,2,EGL_NONE},pb[]={EGL_WIDTH,8,EGL_HEIGHT,8,EGL_NONE};
    if(!eglInitialize(d,NULL,NULL)||!eglChooseConfig(d,want,&cfg,1,&n)||!n){printf("SKIP: no EGL\n");return 77;}
    eglBindAPI(EGL_OPENGL_ES_API);EGLContext c=eglCreateContext(d,cfg,EGL_NO_CONTEXT,ctx);EGLSurface s=eglCreatePbufferSurface(d,cfg,pb);
    if(!c||!eglMakeCurrent(d,s,s,c)){printf("SKIP: no OpenGL ES 3.2\n");return 77;}
    printf("%s\n",glGetString(GL_RENDERER));
    FILE *f=argc>1?fopen(argv[1],"rb"):NULL;static char interp[65536];
    if(!f||!fread(interp,1,sizeof interp-1,f)){printf("no nv2a.frag\n");return 1;}
    fclose(f);
    if(argc>2&&strcmp(argv[2],"-")&&(f=fopen(argv[2],"r"))){
        static char line[65536];
        while(nkeys<1000&&fgets(line,sizeof line,f)){
            char *p=line;int i=0;if(line[0]!='Q')continue;strtol(p+1,&p,10);
            for(;i<37;i++)keys[nkeys][i]=(uint32_t)strtoul(p,&p,16);
            int dup=0;for(int j=0;j<nkeys;j++)dup|=!memcmp(keys[j],keys[nkeys],148);
            if(!dup)nkeys++;
        }
        fclose(f);real=nkeys;
    }
    for(int i=0;i<random&&nkeys<1024;i++){
        uint32_t *k=keys[nkeys++];memset(k,0,148);unsigned st=rnd()%9;
        k[0]=st|(rnd()&0x111u)<<8;for(int j=0;j<4;j++)k[1]|=(rnd()%6)<<(5*j);
        if(rnd()%4){k[2]=rnd();k[3]=rnd();}
        for(int j=0;j<8;j++){k[4+4*j]=rnd();k[5+4*j]=rnd();k[6+4*j]=rnd()&0xfffff;k[7+4*j]=rnd()&0x3ffff&~0x3000u;}
        k[36]=rnd()&7;if(rnd()%3==0)k[36]|=RCV_ATEST;if(rnd()%8==0)k[36]|=RCV_WARP;else if(rnd()%8==0)k[36]|=RCV_CLEAR;if(rnd()%16==0)k[36]|=RCV_PLAIN;
        if(!(k[36]&RCV_ATEST))k[36]&=~7u;
        for(int j=0;j<4;j++)if((k[1]>>(5*j)&31)==5)k[36]|=RCV_CLIP;
    }
    GLuint vs=shader(GL_VERTEX_SHADER,"#version 320 es\nout vec4 v_color,v_d1;out vec4 v_tc[4];out float v_fog;\n"
        "void main(){vec2 p=vec2(gl_VertexID==1?3.0:-1.0,gl_VertexID==2?3.0:-1.0),q=p*0.5+0.5;gl_Position=vec4(p,0.0,1.0);\n"
        "v_color=vec4(q.x,q.y,1.0-q.x,0.2+0.8*q.y);v_d1=vec4(1.0-q.y,q.x*q.y,q.x,1.0-q.x);v_fog=q.x;\n"
        "for(int i=0;i<4;i++)v_tc[i]=vec4(q*(1.0+float(i)*0.3)-0.1*float(i),q.x,1.0);}\n");
    GLuint vao,tex,fbo,t[4];glGenVertexArrays(1,&vao);glBindVertexArray(vao);glGenTextures(1,&tex);glGenTextures(4,t);glGenFramebuffers(1,&fbo);
    for(int i=0;i<4;i++){static uint32_t px[64*64];for(int j=0;j<64*64;j++)px[j]=rnd();
        glActiveTexture(GL_TEXTURE0+i);glBindTexture(GL_TEXTURE_2D,t[i]);glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,64,64);glTexSubImage2D(GL_TEXTURE_2D,0,0,0,64,64,GL_RGBA,GL_UNSIGNED_BYTE,px);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);}
    int tw=timing?1280:W,th=timing?960:H;
    glActiveTexture(GL_TEXTURE5);glBindTexture(GL_TEXTURE_2D,tex);glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,tw,th);
    glBindFramebuffer(GL_FRAMEBUFFER,fbo);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,tex,0);
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    unsigned long hist[2][5]={{0}};int bad=0;double ti=0,tg=0;
    for(int i=0;i<nkeys;i++){
        const uint32_t *k=keys[i];uint32_t cst[21];for(int j=0;j<21;j++)cst[j]=rnd();
        char pre[1024],*src,*gen=rc_fragment_source(k);int m=snprintf(pre,sizeof pre,"#version 330 core\n#define RC_SPECIALIZED\n#define RC_H0 %uu\n#define RC_H1 %uu\n#define RC_H2 %uu\n#define RC_H3 %uu\n#define RC_WORDS ",k[0],k[1],k[2],k[3]);
        if(!gen){printf("setup %d: too long\n",i);return 1;}
        for(int j=0;j<8;j++)m+=snprintf(pre+m,sizeof pre-m,"%suvec4(%uu,%uu,%uu,%uu)",j?",":"",k[4+4*j],k[5+4*j],k[6+4*j],k[7+4*j]);
        src=malloc(m+strlen(interp)+2);sprintf(src,"%s\n%s",pre,strchr(interp,'\n')+1);
        GLuint p=program(vs,src),q=program(vs,gen);
        uniforms(p,k,cst);glViewport(0,0,W,H);glClearColor(.1f,.2f,.3f,.4f);glClear(GL_COLOR_BUFFER_BIT);glDrawArrays(GL_TRIANGLES,0,3);glReadPixels(0,0,W,H,GL_RGBA,GL_UNSIGNED_BYTE,a);
        uniforms(q,k,cst);glClear(GL_COLOR_BUFFER_BIT);glDrawArrays(GL_TRIANGLES,0,3);glReadPixels(0,0,W,H,GL_RGBA,GL_UNSIGNED_BYTE,b);
        unsigned over=0,worst=0;
        for(int j=0;j<W*H*4;j++){unsigned e=(unsigned)abs(a[j]-b[j]);hist[i>=real][e>3?4:e]++;if(e>worst)worst=e;over+=e>2;}
        if(over>W*H*4/200&&bad++<5){printf("setup %d%s: %u values off by more than 2, worst %u\n",i,i<real?" (real)":"",over,worst);if(i<real||bad==1)printf("%s",gen);}
        if(timing&&i<real){glViewport(0,0,tw,th);double x=timed(p),y=timed(q);ti+=x;tg+=y;printf("setup %d stages %u: %.2f -> %.2f ms\n",i,k[0]&255,x,y);}
        free(src);free(gen);glDeleteProgram(p);glDeleteProgram(q);
    }
    for(int i=0;i<2;i++)printf("%s: %d setups, values off by 0/1/2/3/more: %lu %lu %lu %lu %lu\n",i?"random":"real",i?nkeys-real:real,hist[i][0],hist[i][1],hist[i][2],hist[i][3],hist[i][4]);
    if(timing&&real)printf("1280x960, mean: %.2f -> %.2f ms\n",ti/real,tg/real);
    if(glGetError())printf("GL error\n");
    printf("%d setups differ\n",bad);return bad!=0;
}

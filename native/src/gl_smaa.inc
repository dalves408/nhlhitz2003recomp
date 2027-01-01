/* SMAA Ultra for the OpenGL renderer (F1 / Settings "SMAA Ultra" On), included by backend_gl.c.
 * The same three passes as smaa_d3d11.inc on the finished game image, before flip() scales it to the
 * window: luma edges, blending weights (precomputed area and search textures), neighbourhood blending
 * into a framebuffer of its own. The game's render targets are only read. The game image is stored top
 * row first, as in Direct3D (flip() turns it over when it presents), so the reference shader runs as it
 * does on Windows. The shader and lookup tables are the SMAA reference implementation (src/smaa, MIT,
 * Jimenez et al.), built into the player and compiled as GLSL 3.30.
 * Settings: settings.ini [display] smaa=0/1 (RECOMP_SMAA overrides). */
#include "smaa/AreaTex.h"
#include "smaa/SearchTex.h"
#include "smaa/smaa_src.h"

static int smaa_on;                          /* the setting */
static int smaa_failed;
static GLuint smaa_prog[3],smaa_vao,smaa_samp,smaa_area,smaa_search;
static GLuint smaa_tex[3],smaa_fbo[3];       /* edges, weights, result */
static GLint smaa_urt[3];
static int smaa_w,smaa_h;
static const Target *smaa_last;              /* the image the result was made from (the paused overlays reuse it) */

static const char *const smaa_vs_main[3]={
    "out vec2 v_uv;out vec4 v_off[3];\n"
    "void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);v_uv=p;gl_Position=vec4(p*2.0-1.0,0.0,1.0);SMAAEdgeDetectionVS(v_uv,v_off);}\n",
    "out vec2 v_uv;out vec2 v_pix;out vec4 v_off[3];\n"
    "void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);v_uv=p;gl_Position=vec4(p*2.0-1.0,0.0,1.0);SMAABlendingWeightCalculationVS(v_uv,v_pix,v_off);}\n",
    "out vec2 v_uv;out vec4 v_off0;\n"
    "void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);v_uv=p;gl_Position=vec4(p*2.0-1.0,0.0,1.0);SMAANeighborhoodBlendingVS(v_uv,v_off0);}\n"};
static const char *const smaa_fs_main[3]={
    "in vec2 v_uv;in vec4 v_off[3];uniform sampler2D colorTex;out vec4 o;\n"
    "void main(){o=vec4(SMAALumaEdgeDetectionPS(v_uv,v_off,colorTex),0.0,0.0);}\n",
    "in vec2 v_uv;in vec2 v_pix;in vec4 v_off[3];uniform sampler2D edgesTex;uniform sampler2D areaTex;uniform sampler2D searchTex;out vec4 o;\n"
    "void main(){o=SMAABlendingWeightCalculationPS(v_uv,v_pix,v_off,edgesTex,areaTex,searchTex,vec4(0.0));}\n",
    "in vec2 v_uv;in vec4 v_off0;uniform sampler2D colorTex;uniform sampler2D blendTex;out vec4 o;\n"
    "void main(){o=vec4(SMAANeighborhoodBlendingPS(v_uv,v_off0,colorTex,blendTex).rgb,1.0);}\n"};

static GLuint smaa_compile(GLenum type,const char *head,const char *body)
{
    const char *parts[3]={head,smaa_src,body};GLint lens[3]={(GLint)strlen(head),(GLint)sizeof smaa_src,(GLint)strlen(body)};
    GLuint s=glCreateShader(type);GLint ok=0;
    glShaderSource(s,3,parts,lens);glCompileShader(s);glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
    if(!ok){char log[1024]="";glGetShaderInfoLog(s,sizeof log,NULL,log);fprintf(stderr,"[GL-SMAA] shader: %s\n",log);glDeleteShader(s);return 0;}
    return s;
}

static GLuint smaa_lookup(GLenum internal,GLenum format,int w,int h,const void *bytes)
{
    GLuint t;GLint align,row;
    glGetIntegerv(GL_UNPACK_ALIGNMENT,&align);glGetIntegerv(GL_UNPACK_ROW_LENGTH,&row);
    glPixelStorei(GL_UNPACK_ALIGNMENT,1);glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
    glGenTextures(1,&t);glBindTexture(GL_TEXTURE_2D,t);
    glTexImage2D(GL_TEXTURE_2D,0,internal,w,h,0,format,GL_UNSIGNED_BYTE,bytes);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,0);
    glPixelStorei(GL_UNPACK_ALIGNMENT,align);glPixelStorei(GL_UNPACK_ROW_LENGTH,row);
    return t;
}

static int smaa_init(void)
{
    static const char *const vs_head="#version 330\n#define SMAA_GLSL_3 1\n#define SMAA_PRESET_ULTRA 1\n#define SMAA_INCLUDE_VS 1\n#define SMAA_INCLUDE_PS 0\n"
                                     "uniform vec4 smaa_rt;\n#define SMAA_RT_METRICS smaa_rt\n";
    static const char *const fs_head="#version 330\n#define SMAA_GLSL_3 1\n#define SMAA_PRESET_ULTRA 1\n#define SMAA_INCLUDE_VS 0\n#define SMAA_INCLUDE_PS 1\n"
                                     "uniform vec4 smaa_rt;\n#define SMAA_RT_METRICS smaa_rt\n";
    static const char *const names[3][3]={{"colorTex",NULL,NULL},{"edgesTex","areaTex","searchTex"},{"colorTex","blendTex",NULL}};
    if(smaa_prog[2])return 1;
    if(smaa_failed)return 0;
    smaa_failed=1;
    for(int i=0;i<3;i++){
        GLuint vs=smaa_compile(GL_VERTEX_SHADER,vs_head,smaa_vs_main[i]),fs=vs?smaa_compile(GL_FRAGMENT_SHADER,fs_head,smaa_fs_main[i]):0;
        GLint ok=0;
        if(!vs||!fs){if(vs)glDeleteShader(vs);fprintf(stderr,"[GL-SMAA] setup failed; anti-aliasing stays off\n");return 0;}
        GLuint p=glCreateProgram();glAttachShader(p,vs);glAttachShader(p,fs);glLinkProgram(p);
        glDeleteShader(vs);glDeleteShader(fs);glGetProgramiv(p,GL_LINK_STATUS,&ok);
        if(!ok){char log[1024]="";glGetProgramInfoLog(p,sizeof log,NULL,log);fprintf(stderr,"[GL-SMAA] link: %s\n",log);glDeleteProgram(p);
            fprintf(stderr,"[GL-SMAA] setup failed; anti-aliasing stays off\n");return 0;}
        smaa_prog[i]=p;glUseProgram(p);smaa_urt[i]=glGetUniformLocation(p,"smaa_rt");
        for(int k=0;k<3;k++)if(names[i][k])glUniform1i(glGetUniformLocation(p,names[i][k]),k);
    }
    glUseProgram(0);program=0;
    smaa_area=smaa_lookup(GL_RG8,GL_RG,AREATEX_WIDTH,AREATEX_HEIGHT,areaTexBytes);
    smaa_search=smaa_lookup(GL_R8,GL_RED,SEARCHTEX_WIDTH,SEARCHTEX_HEIGHT,searchTexBytes);
    glGenSamplers(1,&smaa_samp);   /* every SMAA read is bilinear, clamped (GLSL has no separate point sampler) */
    glSamplerParameteri(smaa_samp,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glSamplerParameteri(smaa_samp,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glSamplerParameteri(smaa_samp,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glSamplerParameteri(smaa_samp,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glGenVertexArrays(1,&smaa_vao);
    pack_invalidate_bindings(0);
    smaa_failed=0;fprintf(stderr,"[GL-SMAA] ready (Ultra)\n");
    return 1;
}

static int smaa_sized(int w,int h)
{
    static const GLenum fmt[3]={GL_RG8,GL_RGBA8,GL_RGBA8};
    if(smaa_tex[2]&&smaa_w==w&&smaa_h==h)return 1;
    if(smaa_tex[0]){glDeleteTextures(3,smaa_tex);glDeleteFramebuffers(3,smaa_fbo);memset(smaa_tex,0,sizeof smaa_tex);memset(smaa_fbo,0,sizeof smaa_fbo);}
    glGenTextures(3,smaa_tex);glGenFramebuffers(3,smaa_fbo);
    for(int i=0;i<3;i++){
        glBindTexture(GL_TEXTURE_2D,smaa_tex[i]);
        glTexImage2D(GL_TEXTURE_2D,0,fmt[i],w,h,0,i?GL_RGBA:GL_RG,GL_UNSIGNED_BYTE,NULL);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,0);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glBindFramebuffer(GL_FRAMEBUFFER,smaa_fbo[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,smaa_tex[i],0);
        if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE){
            glDeleteTextures(3,smaa_tex);glDeleteFramebuffers(3,smaa_fbo);memset(smaa_tex,0,sizeof smaa_tex);memset(smaa_fbo,0,sizeof smaa_fbo);
            bound_framebuffer=~0u;pack_invalidate_bindings(0);fprintf(stderr,"[GL-SMAA] %dx%d framebuffer incomplete\n",w,h);return 0;}
    }
    bound_framebuffer=~0u;pack_invalidate_bindings(0);
    smaa_w=w;smaa_h=h;fprintf(stderr,"[GL-SMAA] %dx%d\n",w,h);
    return 1;
}

static void smaa_pass(int i,int target,const GLuint *tex,int ntex)
{
    glBindFramebuffer(GL_FRAMEBUFFER,smaa_fbo[target]);
    if(i<2){glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT);}
    glUseProgram(smaa_prog[i]);glUniform4f(smaa_urt[i],1.0f/smaa_w,1.0f/smaa_h,(float)smaa_w,(float)smaa_h);
    for(int k=0;k<ntex;k++){glActiveTexture(GL_TEXTURE0+k);glBindTexture(GL_TEXTURE_2D,tex[k]);glBindSampler(k,smaa_samp);}
    glDrawArrays(GL_TRIANGLES,0,3);
}

static GLuint smaa_lin;   /* gl_overlay.inc: a bilinear sampler when SMAA never ran */
/* The framebuffer that holds r's image anti-aliased, or r's own when SMAA is off or failed. */
static GLuint smaa_apply(Target *r)
{
    int w=(int)(r->w*scale),h=(int)(r->h*scale);
    smaa_last=NULL;
    if(!smaa_on||!r||!r->color||!smaa_init()||!smaa_sized(w,h))return r?r->fbo:0;
    glDisable(GL_SCISSOR_TEST);glDisable(GL_BLEND);glDisable(GL_DEPTH_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_CULL_FACE);
    glColorMask(1,1,1,1);glViewport(0,0,w,h);glBindVertexArray(smaa_vao);
    {GLuint t0[1]={r->color};smaa_pass(0,0,t0,1);}                          /* edges */
    {GLuint t1[3]={smaa_tex[0],smaa_area,smaa_search};smaa_pass(1,1,t1,3);} /* weights */
    {GLuint t2[2]={r->color,smaa_tex[1]};smaa_pass(2,2,t2,2);}             /* blend */
    for(int k=0;k<3;k++){glBindSampler(k,0);bound_samplers[k]=~0u;}bound_samplers[3]=~0u;
    glActiveTexture(GL_TEXTURE0);glBindVertexArray(vao);
    program=0;state_valid=0;bound_framebuffer=~0u;viewport_w=viewport_h=0;pack_invalidate_bindings(0);
    smaa_last=r;
    return smaa_fbo[2];
}

/* What flip() last presented for r: the anti-aliased copy when there is one. */
static GLuint smaa_shown(const Target *r)
{
    return smaa_on&&r&&r==smaa_last&&smaa_fbo[2]&&smaa_w==(int)(r->w*scale)&&smaa_h==(int)(r->h*scale)?smaa_fbo[2]:r->fbo;
}

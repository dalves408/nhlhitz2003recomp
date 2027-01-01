/* JOJO item 14: the Windows build's Esc "Do you want to quit?" prompt and F1
 * settings menu, drawn with OpenGL for the Linux backend. While one is open
 * the game is paused inside flip() (as backend_d3d11.c does) and the game
 * sees neutral pads (nhl_input_block). Settings are kept in the same
 * settings.ini the texture pack and the Linux config app use:
 * $XDG_DATA_HOME/nhlhitz2003/settings.ini (~/.local/share/...), [display].
 * An environment variable that is set still wins at start-up, as on Windows. */
#include <sys/stat.h>
#include <unistd.h>
#include "gl_overlay_font.h"
#include "borders.h"
#include "online_menu.h"        /* the F1 menu's ONLINE tab, shared with Windows */
extern int netplay_on(void);   /* netplay.c */
extern int netplay_lobby_state(void);
extern volatile int nhl_input_block;
extern void xbox_set_vblank_hz(unsigned hz);
/* A phone or tablet: the whole screen in its own shape, every pixel of it. */
#ifdef __ANDROID__
#define DEF_SCALE 0
#define DEF_PICTURE PIC_FILL
#else
#define DEF_SCALE 1
#define DEF_PICTURE PIC_4_3
#endif
static void ov_borders_load(void);static uint32_t *ov_prompts_load(const char *name,int *w,int *h);
enum{IT_RES,IT_FS,IT_PIC,IT_BORDER,IT_PROMPTS,IT_VSYNC,IT_FPS,IT_AA,IT_SHARP,IT_ANISO,IT_HIRES,IT_CLOSE,IT_QUIT,SET_ITEMS};
static const unsigned SET_FPS_HZ[6]={30,60,120,144,240,0};
static const char *const SET_LABEL[SET_ITEMS]={"Render Scale","Fullscreen","Picture","Border","Button icons","VSync","Frame Rate","SMAA Ultra","Sharpening","Anisotropic filter","Hi-res textures","Close menu","Quit game"};
static const char *const SET_RES[6]={"Screen","1x  640x480 (Native)","2x  1280x960","3x  1920x1440","4x  2560x1920","5x  3200x2400"};
static const char *const SET_OFFON[2]={"Off","On"};
static const char *const SET_ANISO[5]={"Off","2x","4x","8x","16x"};
static const char *const SET_SHARP[4]={"Off","Low","Medium","High"};
static const char *const SET_FPS[6]={"30","60 (original)","120","144","240","Uncapped"};
static int ov_mode;            /* 0 none, 1 quit prompt, 2 settings, 3 restart prompt (item 25), 4 the online connection screen */
static int ov_ex;   /* the EXTRAS page's option */
static int ov_page,ov_tabs,ov_paused;   /* F1: PG_SETTINGS, PG_ONLINE or PG_EXTRAS; the cursor is on the tabs; the overlay holds the game */
static int net_stage,net_sel,net_waited,net_left;static char net_name[40];
static void ov_restart(void);
static int s_sharpen,s_vsync,s_fpsi=1,s_hires,s_hires_boot,s_scale_cfg=1;
/* F1 "Sharpening": shows the picture through a small program (as in backend_d3d11.c): away from the average of the
 * four neighbours, less where there is strong contrast already, never past the darkest and brightest of them. */
static int sharpen_show(GLuint tex,int tw,int th,int x,int y,int vw,int vh)
{
    static GLuint prog;static int failed;static GLint u_d,u_k;
    if(!s_sharpen||failed||!tex||vw<1||vh<1)return 0;
    if(!prog){
        static const char *vs="#version 330\nout vec2 uv;void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);uv=vec2(p.x,1.0-p.y);gl_Position=vec4(p*2.0-1.0,0.0,1.0);}\n",
            *fs="#version 330\nin vec2 uv;out vec4 o;uniform sampler2D t;uniform vec2 d;uniform float k;\n"
                "void main(){vec3 c=texture(t,uv).rgb,a=texture(t,uv-vec2(0.0,d.y)).rgb,b=texture(t,uv+vec2(0.0,d.y)).rgb,l=texture(t,uv-vec2(d.x,0.0)).rgb,r=texture(t,uv+vec2(d.x,0.0)).rgb;\n"
                "vec3 lo=min(c,min(min(a,b),min(l,r))),hi=max(c,max(max(a,b),max(l,r)));\n"
                "o=vec4(clamp(c+(c-(a+b+l+r)*0.25)*k*(1.0-(hi-lo)),lo,hi),1.0);}\n";
        GLuint v=glCreateShader(GL_VERTEX_SHADER),f=glCreateShader(GL_FRAGMENT_SHADER);GLint ok=0;
        glShaderSource(v,1,&vs,NULL);glCompileShader(v);glShaderSource(f,1,&fs,NULL);glCompileShader(f);
        prog=glCreateProgram();glAttachShader(prog,v);glAttachShader(prog,f);glLinkProgram(prog);glDeleteShader(v);glDeleteShader(f);
        glGetProgramiv(prog,GL_LINK_STATUS,&ok);
        if(!ok){fprintf(stderr,"[GL] sharpening: setup failed, it stays off\n");glDeleteProgram(prog);prog=0;failed=1;return 0;}
        glUseProgram(prog);glUniform1i(glGetUniformLocation(prog,"t"),0);u_d=glGetUniformLocation(prog,"d");u_k=glGetUniformLocation(prog,"k");
    }
    float rx=(float)tw/vw,ry=(float)th/vh;if(rx<1)rx=1;if(ry<1)ry=1;
    glDisable(GL_BLEND);glDisable(GL_DEPTH_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_CULL_FACE);
    glViewport(x,y,vw,vh);glUseProgram(prog);glUniform2f(u_d,rx/tw,ry/th);glUniform1f(u_k,s_sharpen*0.8f);
    if(!smaa_vao)glGenVertexArrays(1,&smaa_vao);
    glBindVertexArray(smaa_vao);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,tex);
    if(!smaa_samp&&!smaa_lin){glGenSamplers(1,&smaa_lin);glSamplerParameteri(smaa_lin,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glSamplerParameteri(smaa_lin,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glSamplerParameteri(smaa_lin,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glSamplerParameteri(smaa_lin,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);}
    glBindSampler(0,smaa_samp?smaa_samp:smaa_lin);glDrawArrays(GL_TRIANGLES,0,3);
    glBindSampler(0,0);bound_samplers[0]=~0u;glBindVertexArray(vao);
    program=0;state_valid=0;viewport_w=viewport_h=0;pack_invalidate_bindings(0);
    return 1;
}
static char ov_cwd[4096];
static int ov_qsel,ov_sel,ov_armed;

static int ov_cfg_path(char *o,size_t n)
{
    const char *x=getenv("XDG_DATA_HOME"),*h=getenv("HOME"),*p=getenv("NHLHITZ2003_DATA");char d[3500];
    if(p&&*p)snprintf(d,sizeof d,"%s",p);   /* the portable data folder (play.sh) */
    else if(x&&*x)snprintf(d,sizeof d,"%s/nhlhitz2003",x);else if(h&&*h)snprintf(d,sizeof d,"%s/.local/share/nhlhitz2003",h);else return 0;
    mkdir(d,0755);snprintf(o,n,"%s/settings.ini",d);return 1;
}
static int cfg_get_s(const char *sec,const char *key,int def)
{
    char path[4096],line[512],cur[80]="";FILE *f;int v=def;
    if(!ov_cfg_path(path,sizeof path)||!(f=fopen(path,"r")))return def;
    while(fgets(line,sizeof line,f)){char *s=line,k[80];int x;while(*s==' '||*s=='\t')s++;
        if(*s=='['){char *e=strchr(++s,']');if(e){*e=0;snprintf(cur,sizeof cur,"%s",s);}continue;}
        if(strcasecmp(cur,sec)||sscanf(s,"%79[^=]=%d",k,&x)!=2)continue;
        size_t n=strlen(k);while(n&&(k[n-1]==' '||k[n-1]=='\t'))k[--n]=0;if(!strcasecmp(k,key))v=x;}
    fclose(f);return v;
}
static void cfg_put_s(const char *sec,const char *key,int val)
{
    char path[4096],tmp[4200],line[512],cur[80]="";FILE *f,*o;int done=0,in=0;
    if(!ov_cfg_path(path,sizeof path))return;snprintf(tmp,sizeof tmp,"%s.tmp",path);
    if(!(o=fopen(tmp,"w")))return;
    if((f=fopen(path,"r"))){while(fgets(line,sizeof line,f)){char *s=line,k[80];int x;while(*s==' '||*s=='\t')s++;
        if(*s=='['){if(in&&!done){fprintf(o,"%s=%d\n",key,val);done=1;}
            char c2[80];char *e=strchr(s+1,']');snprintf(c2,sizeof c2,"%.*s",e?(int)(e-s-1):0,s+1);snprintf(cur,sizeof cur,"%s",c2);in=!strcasecmp(cur,sec);fputs(line,o);continue;}
        if(in&&!done&&sscanf(s,"%79[^=]=%d",k,&x)==2){size_t n=strlen(k);while(n&&(k[n-1]==' '||k[n-1]=='\t'))k[--n]=0;
            if(!strcasecmp(k,key)){fprintf(o,"%s=%d\n",key,val);done=1;continue;}}
        fputs(line,o);}fclose(f);}
    if(!done){if(in)fprintf(o,"%s=%d\n",key,val);else fprintf(o,"\n[%s]\n%s=%d\n",sec,key,val);}
    fclose(o);rename(tmp,path);
}
static int cfg_get(const char *k,int d){return cfg_get_s("display",k,d);}
static void cfg_put(const char *k,int v){cfg_put_s("display",k,v);}
/* item 25: remember which variables came from settings.ini so a restart hands the child the launch env, not stale values */
static const char *env_injected[16];static int env_injected_n;
static void env_default(const char *name,int v){char b[32];snprintf(b,sizeof b,"%d",v);
    if(!getenv(name)&&env_injected_n<16)env_injected[env_injected_n++]=name;setenv(name,b,0);}
static int fps_index(int hz){int best=0,bd=1<<30;if(hz>=360)hz=0;for(int i=0;i<6;i++){int d=abs((int)SET_FPS_HZ[i]-hz);if(d<bd){bd=d;best=i;}}return best;}
/* Before init() reads its environment: settings.ini fills in what is not set. */
static void ov_settings_load(void)
{
    if(!getcwd(ov_cwd,sizeof ov_cwd))ov_cwd[0]=0;
    om_init(ov_cfg_path,ov_restart);   /* [online]; starting or leaving an online game restarts through ov_restart */
    int present_env=getenv("RECOMP_PRESENT_HZ")!=NULL;
    env_default("RECOMP_RENDER_SCALE",cfg_get("resolution_scale",DEF_SCALE));
    env_default("RECOMP_GL_FULLSCREEN",cfg_get("fullscreen",0)!=0);
    {   /* A new install (no settings.ini yet) starts with VSync on, as on Windows: an existing file is left alone. */
        char sp[4096];
        if(ov_cfg_path(sp,sizeof sp)&&access(sp,F_OK)!=0)cfg_put("vsync",1);
    }
    env_default("RECOMP_GL_VSYNC",cfg_get("vsync",1)!=0);   /* on unless the player turned it off */
    env_default("RECOMP_ANISOTROPY",cfg_get("anisotropy",1));
    /* SMAA Ultra: smaa=0/1; an older settings file with MSAA on (msaa=2..8) starts with it on.
     * The old msaa= setting is not used any more (RECOMP_GL_MSAA still sets MSAA for developers). */
    env_default("RECOMP_SMAA",cfg_get("smaa",cfg_get("msaa",1)>1)!=0);
    {int hz=cfg_get("frame_rate",60);s_fpsi=fps_index(hz);
     if(!present_env){env_default("RECOMP_PRESENT_HZ",(int)SET_FPS_HZ[s_fpsi]);
        if(SET_FPS_HZ[s_fpsi]&&SET_FPS_HZ[s_fpsi]!=60)xbox_set_vblank_hz(SET_FPS_HZ[s_fpsi]);}}
    nhl_ex_load(cfg_get_s);nhl_pic_load(cfg_get_s,DEF_PICTURE);
    ov_borders_load();nhl_prompts_set(getenv("RECOMP_PROMPTS")?atoi(getenv("RECOMP_PROMPTS")):cfg_get("prompts",0));nhl_prompts_init(ov_prompts_load);
    s_sharpen=getenv("RECOMP_SHARPEN")?atoi(getenv("RECOMP_SHARPEN")):cfg_get("sharpen",0);if(s_sharpen<0||s_sharpen>3)s_sharpen=0;
    s_hires=getenv("RECOMP_HIRES")?atoi(getenv("RECOMP_HIRES"))!=0:cfg_get_s("textures","enabled",0)!=0;s_hires_boot=s_hires;
    {const char *rs=getenv("RECOMP_RENDER_SCALE");int sc=rs?atoi(rs):cfg_get("resolution_scale",DEF_SCALE);if(sc==1&&s_hires){s_hires=0;cfg_put_s("textures","enabled",0);}}   /* item 27: 1x means hi-res off */
}
static int msaa_clamp(int want)
{   /* the most samples, up to the choice, the context supports (as msaa_effective) */
    GLint mx=1;glGetIntegerv(GL_MAX_SAMPLES,&mx);int n=want>=8?8:want>=4?4:want>=2?2:1;while(n>1&&n>mx)n>>=1;return n;
}
/* "Screen" with the size it comes to */
static int ov_res_text(char *o,size_t n)
{
    int w,h,vw,vh;SDL_GL_GetDrawableSize(window,&w,&h);nhl_pic_fit(w,h,&vw,&vh);
    snprintf(o,n,"Screen  %dx%d",vw,vh);return 1;
}
static void ov_settings_after_init(void)
{
    {const char *m=getenv("RECOMP_GL_MSAA");msaa=msaa_want=msaa_clamp(m?atoi(m):1);if(msaa>1)fprintf(stderr,"[GL-MSAA] %dx\n",msaa);}
    {const char *s=getenv("RECOMP_SMAA");smaa_on=s&&atoi(s)!=0;if(smaa_on)fprintf(stderr,"[GL-SMAA] on\n");}
    const char *v=getenv("RECOMP_GL_VSYNC");s_vsync=v&&atoi(v)!=0;
    s_fpsi=fps_index((int)present_hz);s_scale_cfg=(int)scale;
    {const char *s=getenv("RECOMP_RENDER_SCALE");if(s&&atoi(s)>=0&&atoi(s)<=5)s_scale_cfg=atoi(s);}
}
static void ov_apply_swap(void)
{   /* the JOJO item 5 cap-sync choice follows the frame rate, as at start-up */
    const char *cs=getenv("RECOMP_GL_CAP_SYNC");int c=cs?atoi(cs):0;
    int n=present_hz>=59&&present_hz<=61?1:present_hz>=29&&present_hz<=31?2:0;
    cap_sync=0;SDL_GL_SetSwapInterval(s_vsync);
    if(c&&n){int iv=c<0?-n:n;if(SDL_GL_SetSwapInterval(iv)!=0&&iv<0)SDL_GL_SetSwapInterval(iv=n);cap_sync=iv;}
    next_present_ns=0;
}
static int aniso_index(void){return anisotropy>=16?4:anisotropy>=8?3:anisotropy>=4?2:anisotropy>=2?1:0;}
/* item 27: at Render Scale 1x (or with no pack) hi-res is off, dark and skipped, as backend_d3d11.c */
static int set_disabled(int i){return i==IT_HIRES&&(s_scale_cfg==1||!hitz_gl_pack_available(5));}
static int set_count(int i)
{
    switch(i){case IT_ANISO:return 5;case IT_RES:case IT_FPS:return 6;case IT_PIC:return PIC_COUNT;case IT_BORDER:return nhl_border_count();case IT_PROMPTS:return nhl_prompts_count();case IT_SHARP:return 4;
    case IT_AA:case IT_FS:case IT_VSYNC:case IT_HIRES:return 2;}return 0;
}
static int set_get(int i)
{
    switch(i){case IT_RES:return s_scale_cfg;case IT_FS:return (SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN_DESKTOP)?1:0;
    case IT_PIC:return nhl_pic_place(nhl_pic);case IT_BORDER:return nhl_border;case IT_PROMPTS:return nhl_prompts;case IT_SHARP:return s_sharpen;case IT_VSYNC:return s_vsync;case IT_FPS:return s_fpsi;case IT_ANISO:return aniso_index();case IT_AA:return smaa_on;case IT_HIRES:return s_hires;}
    return 0;
}
static const char *set_text(int i)
{
    static char b[96];int v=set_get(i);
    switch(i){
    case IT_RES:if(!v&&!ov_res_text(b,sizeof b))break;return v?SET_RES[v]:b;
    case IT_PIC:return nhl_pic_name[nhl_pic];case IT_BORDER:return nhl_border_name(v);case IT_PROMPTS:return nhl_prompts_name(v);case IT_SHARP:return SET_SHARP[v];case IT_FPS:return SET_FPS[v];case IT_ANISO:return SET_ANISO[v];
    case IT_FS:case IT_VSYNC:case IT_AA:return SET_OFFON[v];
    case IT_HIRES:{   /* JOJO item 24: plain On/Off when it matches this session's pack state */
        if(s_scale_cfg==1)return "Off (Needs 2x+)";   /* item 27: everything applies live */
        if(!hitz_gl_pack_available(5))return "Off (no pack)";
        return SET_OFFON[v];}}
    return "";
}
static void set_put(int i,int v)
{
    switch(i){
    case IT_RES:s_scale_cfg=v;cfg_put("resolution_scale",s_scale_cfg);fit_want=!v;if(v)scale_want=(unsigned)v;
        if(s_scale_cfg==1&&s_hires){s_hires=0;cfg_put_s("textures","enabled",0);hitz_gl_pack_set_live(0);textures_flush();}break;   /* 1x turns hi-res off */   /* item 27: targets rebuilt after this frame */
    case IT_FS:SDL_SetWindowFullscreen(window,v?SDL_WINDOW_FULLSCREEN_DESKTOP:0);cfg_put("fullscreen",v);break;
    case IT_PIC:nhl_pic_set(nhl_pic_order[v]);cfg_put("picture",nhl_pic);break;
    case IT_BORDER:nhl_border_set(v);break;
    case IT_PROMPTS:nhl_prompts_set(v);cfg_put("prompts",v);break;
    case IT_SHARP:s_sharpen=v;cfg_put("sharpen",v);break;
    case IT_VSYNC:s_vsync=v;cfg_put("vsync",v);ov_apply_swap();break;
    case IT_FPS:s_fpsi=v;present_hz=SET_FPS_HZ[v];cfg_put("frame_rate",(int)SET_FPS_HZ[v]);xbox_set_vblank_hz(SET_FPS_HZ[v]?SET_FPS_HZ[v]:60);ov_apply_swap();break;
    case IT_ANISO:{float a=v?(float)(1<<v):1.0f,mx=1;
        if(epoxy_gl_version()>=46||epoxy_has_gl_extension("GL_EXT_texture_filter_anisotropic"))glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT,&mx);
        anisotropy=a>mx?mx:a;aniso_dirty=1;cfg_put("anisotropy",v?1<<v:1);break;}
    case IT_AA:smaa_on=v;cfg_put("smaa",v);break;   /* applied from the next frame */
    case IT_HIRES:s_hires=v;cfg_put_s("textures","enabled",v);if(hitz_gl_pack_available(5)){hitz_gl_pack_set_live(v);textures_flush();}break;   /* item 26: live, as on Windows */
    }
}
/* ---- drawing: one small program, quads from two alpha atlases ---- */
typedef struct{float x,y,u,v,r,g,b,a;}OvVert;
/* The look of ui/hitz_ui.c (config.exe and the Windows overlays): the art from scripts/make_ui_art.py
 * (ui/art/back.png, wordmark.png, puck.png, found beside the player like the shaders), dark glass with
 * a chrome edge, the manual's gunmetal plates, spinner rows with the selected one in yellow, fire
 * buttons and the A/B help bar. Textures 0/1 are the font atlases (alpha in .r), 2-4 the pictures. */
#include <png.h>
#ifndef HITZ_UI_ART_DIR
#define HITZ_UI_ART_DIR ""
#endif
enum{OV_ART_BACK=2,OV_ART_WORDMARK,OV_ART_PUCK,OV_ART_BORDER,OV_ART_ICONS,OV_TEX_N};
static GLuint ov_prog,ov_vao,ov_vbo,ov_tex[OV_TEX_N];static GLint ov_usz,ov_umode;
static int ov_art_w[OV_TEX_N],ov_art_h[OV_TEX_N];
static OvVert ov_buf[24000];static int ov_n,ov_cur;
static float ov_sw,ov_sh,ov_alpha=1;   /* ov_alpha: all of it, for the chat pop-up's fade */
/* RGBA, from $HITZ_UI_ART, ../ui/art beside the player (the packaged layout) or the source tree */
static int ov_png(int slot,const char *path)
{
    png_image im;memset(&im,0,sizeof im);im.version=PNG_IMAGE_VERSION;
    if(!png_image_begin_read_from_file(&im,path))return 0;
    im.format=PNG_FORMAT_RGBA;
    unsigned char *px=im.width>8192||im.height>8192?NULL:malloc(PNG_IMAGE_SIZE(im));
    if(!px||!png_image_finish_read(&im,NULL,px,0,NULL)){free(px);png_image_free(&im);return 0;}
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,ov_tex[slot]);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,(GLsizei)im.width,(GLsizei)im.height,0,GL_RGBA,GL_UNSIGNED_BYTE,px);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    ov_art_w[slot]=(int)im.width;ov_art_h[slot]=(int)im.height;free(px);
    return 1;
}
/* One of ui/art/prompts for prompts.c: 0xAARRGGBB pixels. */
static int ov_art_dirs(const char *dirs[3]);
static uint32_t *ov_prompts_load(const char *name,int *w,int *h)
{
    const char *dirs[3];char path[4096];ov_art_dirs(dirs);
    for(int d=0;d<3;d++){
        png_image im;memset(&im,0,sizeof im);im.version=PNG_IMAGE_VERSION;
        if(!dirs[d]||!*dirs[d])continue;
        snprintf(path,sizeof path,"%s/prompts/%s",dirs[d],name);
        if(!png_image_begin_read_from_file(&im,path))continue;
        im.format=PNG_FORMAT_BGRA;
        uint32_t *px=im.width>4096||im.height>4096?NULL:malloc(PNG_IMAGE_SIZE(im));
        if(!px||!png_image_finish_read(&im,NULL,px,0,NULL)){free(px);png_image_free(&im);continue;}
        *w=(int)im.width;*h=(int)im.height;return px;
    }
    return NULL;
}
static int ov_art_load(int slot,const char *name)
{
    char path[4096];const char *dirs[3];ov_art_dirs(dirs);
    for(int d=0;d<3;d++){
        if(!dirs[d]||!*dirs[d])continue;
        snprintf(path,sizeof path,"%s/%s",dirs[d],name);
        if(ov_png(slot,path))return 1;
    }
    fprintf(stderr,"[GL-OVERLAY] %s not found: plain drawing\n",name);
    return 0;
}
static int ov_art_dirs(const char *dirs[3])
{
    static char beside[4200];char exe[4096];ssize_t n=readlink("/proc/self/exe",exe,sizeof exe-1);
    dirs[0]=getenv("HITZ_UI_ART");dirs[1]=NULL;dirs[2]=HITZ_UI_ART_DIR;
    if(n>0){char *sl;exe[n]=0;sl=strrchr(exe,'/');if(sl){*sl=0;snprintf(beside,sizeof beside,"%s/../ui/art",exe);dirs[1]=beside;}}
    return 3;
}
static void ov_gl_init(void)
{
    if(ov_prog)return;
    static const char *vsrc="#version 330 core\nlayout(location=0) in vec2 p;layout(location=1) in vec2 t;layout(location=2) in vec4 c;uniform vec2 sz;out vec2 vt;out vec4 vc;\n"
        "void main(){vt=t;vc=c;gl_Position=vec4(p.x/sz.x*2.0-1.0,1.0-p.y/sz.y*2.0,0.0,1.0);}\n";
    static const char *fsrc="#version 330 core\nin vec2 vt;in vec4 vc;uniform sampler2D tx;uniform int mode;out vec4 o;\n"
        "void main(){vec4 t=texture(tx,vt);o=mode==1?t*vc:vec4(vc.rgb,vc.a*t.r);}\n";
    GLuint vs=glCreateShader(GL_VERTEX_SHADER),fs=glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(vs,1,&vsrc,NULL);glCompileShader(vs);glShaderSource(fs,1,&fsrc,NULL);glCompileShader(fs);
    ov_prog=glCreateProgram();glAttachShader(ov_prog,vs);glAttachShader(ov_prog,fs);glLinkProgram(ov_prog);
    {GLint ok=0;glGetProgramiv(ov_prog,GL_LINK_STATUS,&ok);if(!ok)fprintf(stderr,"[GL-OVERLAY] program link failed\n");}
    ov_usz=glGetUniformLocation(ov_prog,"sz");ov_umode=glGetUniformLocation(ov_prog,"mode");
    glGenVertexArrays(1,&ov_vao);glBindVertexArray(ov_vao);glGenBuffers(1,&ov_vbo);glBindBuffer(GL_ARRAY_BUFFER,ov_vbo);
    glEnableVertexAttribArray(0);glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,sizeof(OvVert),(void*)0);
    glEnableVertexAttribArray(1);glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,sizeof(OvVert),(void*)8);
    glEnableVertexAttribArray(2);glVertexAttribPointer(2,4,GL_FLOAT,GL_FALSE,sizeof(OvVert),(void*)16);
    glGenTextures(OV_TEX_N,ov_tex);
    for(int i=0;i<2;i++){glBindTexture(GL_TEXTURE_2D,ov_tex[i]);glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glTexImage2D(GL_TEXTURE_2D,0,GL_R8,i?font_body_w:font_title_w,i?font_body_h:font_title_h,0,GL_RED,GL_UNSIGNED_BYTE,i?font_body_px:font_title_px);
        glPixelStorei(GL_UNPACK_ALIGNMENT,4);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);}
    ov_art_load(OV_ART_BACK,"back.png");ov_art_load(OV_ART_WORDMARK,"wordmark.png");ov_art_load(OV_ART_PUCK,"puck.png");
}
static void ov_flush(void)
{
    if(!ov_n)return;glBindTexture(GL_TEXTURE_2D,ov_tex[ov_cur]);glUniform1i(ov_umode,ov_cur>=OV_ART_BACK);
    glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)(ov_n*sizeof(OvVert)),ov_buf,GL_STREAM_DRAW);glDrawArrays(GL_TRIANGLES,0,ov_n);ov_n=0;
}
static void ov_vert(float x,float y,float u,float v,unsigned rgb,float a)
{
    OvVert q={x,y,u,v,((rgb>>16)&255)/255.f,((rgb>>8)&255)/255.f,(rgb&255)/255.f,a*ov_alpha};ov_buf[ov_n++]=q;
}
/* any four corners (top left, top right, bottom right, bottom left), top and bottom colours */
static void ov_quad4(int tex,const float *xy,const float *uv,unsigned top,unsigned bot,float a)
{
    static const int ix[6]={0,1,2,0,2,3};
    if(tex!=ov_cur){ov_flush();ov_cur=tex;}if(ov_n+6>(int)(sizeof ov_buf/sizeof ov_buf[0]))ov_flush();
    for(int i=0;i<6;i++){int k=ix[i];ov_vert(xy[k*2],xy[k*2+1],uv[k*2],uv[k*2+1],k<2?top:bot,a);}
}
static void ov_quad(int font,float x0,float y0,float x1,float y1,float u0,float v0,float u1,float v1,unsigned rgb,float a)
{
    float xy[8]={x0,y0,x1,y0,x1,y1,x0,y1},uv[8]={u0,v0,u1,v0,u1,v1,u0,v1};ov_quad4(font,xy,uv,rgb,rgb,a);
}
#define FONT_W(f) ((f)?font_body_w:font_title_w)
#define FONT_H(f) ((f)?font_body_h:font_title_h)
#define FONT_CW(f) ((f)?font_body_cw:font_title_cw)
#define FONT_CH(f) ((f)?font_body_ch:font_title_ch)
#define FONT_ADV(f) ((f)?font_body_adv:font_title_adv)
static void ov_solid_uv(float *uv)
{   /* the solid block in the body atlas's last cell */
    float cw=font_body_cw,ch=font_body_ch,cx=((95%16)*cw+cw/2)/font_body_w,cy=((95/16)*ch+ch/2)/font_body_h;
    for(int i=0;i<4;i++){uv[i*2]=cx;uv[i*2+1]=cy;}
}
static void ov_rect(float x0,float y0,float x1,float y1,unsigned rgb,float a)
{
    float xy[8]={x0,y0,x1,y0,x1,y1,x0,y1},uv[8];ov_solid_uv(uv);ov_quad4(1,xy,uv,rgb,rgb,a);
}
/* a parallelogram slanted by k at each end, shaded top to bottom */
static void ov_slant(float x0,float y0,float x1,float y1,float k,unsigned top,unsigned bot,float a)
{
    float xy[8]={x0+k,y0,x1,y0,x1-k,y1,x0,y1},uv[8];ov_solid_uv(uv);ov_quad4(1,xy,uv,top,bot,a);
}
static void ov_line(float x0,float y0,float x1,float y1,float w,unsigned rgb,float a)
{   /* a straight edge as a thin quad */
    float dx=x1-x0,dy=y1-y0,l=sqrtf(dx*dx+dy*dy);if(l<=0)return;float nx=-dy/l*w/2,ny=dx/l*w/2;
    float xy[8]={x0+nx,y0+ny,x1+nx,y1+ny,x1-nx,y1-ny,x0-nx,y0-ny},uv[8];ov_solid_uv(uv);ov_quad4(1,xy,uv,rgb,rgb,a);
}
static void ov_slant_edge(float x0,float y0,float x1,float y1,float k,float w,unsigned rgb)
{
    ov_line(x0+k,y0,x1,y0,w,rgb,1);ov_line(x1,y0,x1-k,y1,w,rgb,1);ov_line(x1-k,y1,x0,y1,w,rgb,1);ov_line(x0,y1,x0+k,y0,w,rgb,1);
}
static void ov_box_edge(float x0,float y0,float x1,float y1,float w,unsigned rgb)
{
    ov_rect(x0,y0,x1,y0+w,rgb,1);ov_rect(x0,y1-w,x1,y1,rgb,1);ov_rect(x0,y0,x0+w,y1,rgb,1);ov_rect(x1-w,y0,x1,y1,rgb,1);
}
static void ov_tri(float cx,float cy,float s,int dir,unsigned rgb)
{
    float xy[8]={cx-dir*s,cy-s,cx+dir*s,cy,cx+dir*s,cy,cx-dir*s,cy+s},uv[8];ov_solid_uv(uv);ov_quad4(1,xy,uv,rgb,rgb,1);
}
/* a picture into the box: cover crops it (keeping the bottom), otherwise it fits inside, centred */
static void ov_art(int slot,float x0,float y0,float x1,float y1,int cover,float a)
{
    float w=(float)ov_art_w[slot],h=(float)ov_art_h[slot],dw=x1-x0,dh=y1-y0,u0=0,v0=0,u1=1,v1=1;
    if(w<=0||h<=0||dw<=0||dh<=0)return;
    if(cover){if(w*dh>h*dw){float sw=h*dw/dh;u0=(w-sw)/2/w;u1=1-u0;}else{float sh=w*dh/dw;v0=(h-sh)/h;}}
    else{if(w*dh>h*dw){float nh=h*dw/w;y0+=(dh-nh)/2;y1=y0+nh;}else{float nw=w*dh/h;x0+=(dw-nw)/2;x1=x0+nw;}}
    float xy[8]={x0,y0,x1,y0,x1,y1,x0,y1},uv[8]={u0,v0,u1,v0,u1,v1,u0,v1};ov_quad4(slot,xy,uv,0xFFFFFF,0xFFFFFF,a);
}
static float ov_text_w(int f,const char *s,float px){float w=0;for(;*s;s++){int c=(unsigned char)*s;if(c<32||c>126)c='?';w+=FONT_ADV(f)[c-32];}return w*px/48.f;}
/* item 25: the largest size <= px at which s fits in maxw (glyph overhang included) */
static float ov_fit(int f,const char *s,float px,float maxw){float w=ov_text_w(f,s,px)+px/12.f;return (w>maxw&&w>0)?px*maxw/w:px;}
/* align: 0 left, 1 center, 2 right, in the box x0..x1; vertically centred on cy */
static void ov_text(int f,const char *s,float px,float x0,float x1,float cy,int align,unsigned rgb)
{
    float k=px/48.f,w=ov_text_w(f,s,px),x=align==0?x0:align==1?(x0+x1-w)/2:x1-w;
    float cw=FONT_CW(f),ch=FONT_CH(f),y=cy-ch*k/2;
    for(;*s;s++){int c=(unsigned char)*s;if(c<32||c>126)c='?';int i=c-32;float u=(i%16)*cw,v=(i/16)*ch;
        if(c!=' ')ov_quad(f,x-2*k,y,x+(cw-2)*k,y+ch*k,u/FONT_W(f),v/FONT_H(f),(u+cw-2)/FONT_W(f),(v+ch)/FONT_H(f),rgb,1);
        x+=FONT_ADV(f)[i]*k;}
}
#define OV_WHITE 0xF6F8FC
#define OV_TEXT 0xCEDAEC
#define OV_DIM 0x7688A6
#define OV_YELLOW 0xFFD400
#define OV_ORANGE 0xFF7A00
#define OV_RED 0xD62218
#define OV_CHROME 0xC6CCD6
#define OV_STEEL 0x38609C
#define OV_PANEL 0x071024
/* the dialog's backdrop: the art (the fire at its foot) under dark glass, with a chrome edge */
static void ov_frame(float x0,float y0,float x1,float y1,float s)
{
    ov_rect(x0,y0,x1,y1,0x020918,1);
    ov_art(OV_ART_BACK,x0,y0,x1,y1,1,1);
    ov_rect(x0,y0,x1,y1,OV_PANEL,150/255.f);
    ov_box_edge(x0,y0,x1,y1,2*s,OV_CHROME);
}
/* the puck and the HITZ 20-03 wordmark, h tall; returns the right edge */
static float ov_brand(float x,float y,float h)
{
    ov_art(OV_ART_PUCK,x,y,x+h,y+h,0,1);
    if(ov_art_h[OV_ART_WORDMARK]<=0)return x+h;
    float w=h*ov_art_w[OV_ART_WORDMARK]/ov_art_h[OV_ART_WORDMARK];
    ov_art(OV_ART_WORDMARK,x+h*0.95f,y+h/20,x+h*0.95f+w,y+h,0,1);
    return x+h*0.95f+w;
}
/* the manual's header plate with a title */
static void ov_plate(float x0,float y0,float x1,float y1,const char *t,float s)
{
    float k=(y1-y0)/2;
    ov_slant(x0,y0,x1,y1,k,0x545A66,0x16191F,1);ov_slant_edge(x0,y0,x1,y1,k,2*s,OV_CHROME);
    ov_rect(x0+k,y1+3*s,x1,y1+5*s,OV_ORANGE,1);ov_rect(x0+k+2*s,y1+6*s,x1-40*s,y1+7*s,OV_RED,1);
    ov_text(0,t,ov_fit(0,t,(y1-y0)*0.78f,x1-x0-2*k),x0+k,x1-k,(y0+y1)/2,1,OV_WHITE);
}
static void ov_button(float x0,float y0,float x1,float y1,const char *t,int sel,float s)
{
    float k=10*s;
    if(sel){ov_slant(x0,y0,x1,y1,k,0xFFA018,OV_RED,1);ov_slant_edge(x0,y0,x1,y1,k,1.5f*s,OV_YELLOW);}
    else{ov_slant(x0,y0,x1,y1,k,0x545A66,0x16191F,1);ov_slant_edge(x0,y0,x1,y1,k,1.5f*s,OV_CHROME);}
    ov_text(0,t,ov_fit(0,t,(y1-y0)*0.62f,x1-x0-2*k),x0,x1,(y0+y1)/2,1,OV_WHITE);
}
/* a setting: label, then "<  value  >" */
static void ov_option(float x0,float y0,float x1,float y1,const char *label,const char *value,int sel,int dis,float s)
{
    float bw=(x1-x0)*0.46f,h=y1-y0,tp=h*0.62f;
    if(sel){ov_rect(x0,y0,x1,y1,0x102A5C,1);ov_box_edge(x0,y0,x1,y1,1*s,OV_STEEL);ov_rect(x0,y0+6*s,x0+4*s,y1,OV_ORANGE,1);}
    ov_text(1,label,ov_fit(1,label,tp,x1-bw-x0-24*s),x0+16*s,x1,(y0+y1)/2,0,dis?OV_DIM:sel?OV_YELLOW:OV_TEXT);
    float bx0=x1-bw,bx1=x1-6*s,by0=y0+3*s,by1=y1-3*s,a=by1-by0;
    ov_rect(bx0,by0,bx1,by1,0x080A0E,1);ov_box_edge(bx0,by0,bx1,by1,1*s,sel&&!dis?OV_CHROME:OV_STEEL);
    unsigned arrow=dis?OV_DIM:sel?OV_YELLOW:OV_DIM;
    ov_tri(bx0+a/2,(by0+by1)/2,4*s,-1,arrow);ov_tri(bx1-a/2,(by0+by1)/2,4*s,1,arrow);
    ov_text(1,value,ov_fit(1,value,tp*0.95f,bw-2*a),bx0+a,bx1-a,(by0+by1)/2,1,dis?OV_DIM:OV_WHITE);
}
/* the help bar: Xbox buttons in their colours, what they do, and a line for the keyboard */
static void ov_hints(float x0,float x1,float cy,float h,const char *a,const char *b,const char *keys,float s)
{
    const char *lab[2]={a,b};const char *btn[2]={"A","B"};unsigned col[2]={0x40BA34,0xDE2622};float x=x0;
    static int made=-1;int st=nhl_prompts_style(-1)+1;       /* the device's own icons for A and B */
    if(made!=st){uint32_t *px=malloc(2*96*96*4);made=st;ov_art_w[OV_ART_ICONS]=0;
        if(px&&nhl_prompts_icon(NPB_A,96,px)&&nhl_prompts_icon(NPB_B,96,px+96*96)){
            ov_flush();glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,ov_tex[OV_ART_ICONS]);ov_cur=-1;
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,96,192,0,GL_BGRA,GL_UNSIGNED_BYTE,px);glGenerateMipmap(GL_TEXTURE_2D);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            ov_art_w[OV_ART_ICONS]=96;ov_art_h[OV_ART_ICONS]=192;}
        free(px);}
    for(int i=0;i<(b?2:1);i++){
        if(ov_art_w[OV_ART_ICONS]){float g=h*1.35f;ov_quad(OV_ART_ICONS,x-(g-h)/2,cy-g/2,x+h+(g-h)/2,cy+g/2,0,i*0.5f,1,i*0.5f+0.5f,0xFFFFFF,1);}
        else{ov_rect(x,cy-h/2,x+h,cy+h/2,col[i],1);ov_box_edge(x,cy-h/2,x+h,cy+h/2,1*s,OV_CHROME);ov_text(1,btn[i],h*0.8f,x,x+h,cy,1,OV_WHITE);}
        x+=h+6*s;
        ov_text(0,lab[i],h*0.8f,x,x1,cy,0,OV_WHITE);x+=ov_text_w(0,lab[i],h*0.8f)+22*s;}
    ov_text(1,keys,ov_fit(1,keys,h*0.62f,x1-x),x,x1,cy,2,OV_TEXT);
}
/* ---- the online screens (online_menu.c, online_draw.inc) with the parts above ---- */
typedef struct{float s,ox,oy;}Od;
#define ODX(v) (o->ox+(v)*o->s)
#define ODY(v) (o->oy+(v)*o->s)
static void od_rect(Od *o,float x0,float y0,float x1,float y1,unsigned rgb){ov_rect(ODX(x0),ODY(y0),ODX(x1),ODY(y1),rgb,1);}
static void od_edge(Od *o,float x0,float y0,float x1,float y1,unsigned rgb){ov_box_edge(ODX(x0),ODY(y0),ODX(x1),ODY(y1),o->s,rgb);}
static void od_text(Od *o,int font,const char *t,float x0,float y0,float x1,float y1,int align,unsigned rgb)
{   /* fine and body text are the body atlas, headings the title one */
    int f=font==2?0:1;float px=(font==0?15.f:font==1?18.5f:22.f)*o->s,w=(x1-x0)*o->s;char b[256];
    snprintf(b,sizeof b,"%s",t?t:"");
    {float t=ov_text_w(f,b,px);if(t>w)px*=w/t>0.65f?w/t*0.99f:0.65f;}   /* a little too long: smaller; far too long: cut */
    if(ov_text_w(f,b,px)>w){size_t n=strlen(b);while(n>0){n--;snprintf(b+n,sizeof b-n,"...");if(ov_text_w(f,b,px)<=w)break;}}
    ov_text(f,b,px,ODX(x0),ODX(x1),ODY((y0+y1)/2),align,rgb);
}
static void od_option(Od *o,float x0,float y0,float x1,float y1,const char *l,const char *v,int sel,int dis){ov_option(ODX(x0),ODY(y0),ODX(x1),ODY(y1),l,v,sel,dis,o->s);}
static void od_button(Od *o,float x0,float y0,float x1,float y1,const char *t,int sel){ov_button(ODX(x0),ODY(y0),ODX(x1),ODY(y1),t,sel,o->s);}
static void od_plate(Od *o,float x0,float y0,float x1,float y1,const char *t){ov_plate(ODX(x0),ODY(y0),ODX(x1),ODY(y1),t,o->s);}
static void od_frame(Od *o,float w,float h){ov_frame(ODX(0),ODY(0),ODX(w),ODY(h),o->s);}
static void od_hints(Od *o,float x0,float y0,float x1,float y1,const char *a,const char *b,const char *keys){ov_hints(ODX(x0),ODX(x1),ODY((y0+y1)/2),(y1-y0)*o->s,a,b,keys,o->s);}
#include "online_draw.inc"
/* GL state for the overlay's own drawing into the window, and the backend's back afterwards */
static void ov_gl_begin(int cw,int ch)
{
    ov_gl_init();ov_sw=(float)cw;ov_sh=(float)ch;
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER,0);glViewport(0,0,cw,ch);
    glDisable(GL_DEPTH_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_CULL_FACE);glDisable(GL_SCISSOR_TEST);
    glColorMask(1,1,1,1);glEnable(GL_BLEND);glBlendEquation(GL_FUNC_ADD);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(ov_prog);glUniform2f(ov_usz,(float)cw,(float)ch);glUniform1i(glGetUniformLocation(ov_prog,"tx"),0);
    glActiveTexture(GL_TEXTURE0);glBindSampler(0,0);glBindVertexArray(ov_vao);glBindBuffer(GL_ARRAY_BUFFER,ov_vbo);ov_n=0;ov_cur=1;
}
static void ov_gl_end(void)
{
    ov_flush();glDisable(GL_BLEND);glBindBuffer(GL_ARRAY_BUFFER,vbo);glBindVertexArray(vao);
    program=0;state_valid=0;bound_framebuffer=~0u;viewport_w=viewport_h=0;pack_invalidate_bindings(0);for(int i=0;i<4;i++)bound_samplers[i]=~0u;
}
/* Where the borders are: $HITZ_BORDERS, or ../borders beside the player, or the source tree; and the player's own in
 * the data folder's "borders", which gets the how-to. */
static void ov_borders_load(void)
{
    char exe[4096],ship[4200]="",own[4096],rd[4300],to[4300],ini[4096];const char *e=getenv("HITZ_BORDERS");
    ssize_t n=readlink("/proc/self/exe",exe,sizeof exe-1);
    if(!ov_cfg_path(ini,sizeof ini))return;
    if(e&&*e)snprintf(ship,sizeof ship,"%s",e);
    else if(n>0){char *sl;exe[n]=0;if((sl=strrchr(exe,'/')))*sl=0;snprintf(ship,sizeof ship,"%s/../borders",exe);}
    if(access(ship,F_OK))snprintf(ship,sizeof ship,"%s/../../borders",HITZ_UI_ART_DIR);
    snprintf(own,sizeof own,"%s",ini);{char *sl=strrchr(own,'/');snprintf(sl,sizeof own-(size_t)(sl-own),"/borders");}
    mkdir(own,0755);
    snprintf(rd,sizeof rd,"%s/README.txt",ship);snprintf(to,sizeof to,"%s/README.txt",own);
    if(access(to,F_OK)){FILE *a=fopen(rd,"rb"),*b=a?fopen(to,"wb"):NULL;int c;if(b){while((c=fgetc(a))!=EOF)fputc(c,b);fclose(b);}if(a)fclose(a);}
    nhl_border_init(ship,own,ini);
    fprintf(stderr,"[GL] borders: %d, in use: %s\n",nhl_border_count()-1,nhl_border_name(nhl_border));
}
/* The chosen border in the part of the window the picture leaves free: only the strips, the rest would be hidden. */
static void ov_border(int w,int h,int vw,int vh)
{
    static int have=-1;
    if(!nhl_border||(w-vw<4&&h-vh<4))return;
    ov_gl_begin(w,h);
    if(have!=nhl_border){have=nhl_border;ov_art_w[OV_ART_BORDER]=0;
        if(!ov_png(OV_ART_BORDER,nhl_border_path(have)))fprintf(stderr,"[GL] border %s: not a picture that can be read\n",nhl_border_path(have));}
    if(ov_art_w[OV_ART_BORDER]>0){
        int bw=ov_art_w[OV_ART_BORDER],bh=ov_art_h[OV_ART_BORDER],x=(w-vw)/2,y=(h-vh)/2;float u0,v0,u1,v1;
        nhl_border_cover(bw,bh,w,h,&u0,&v0,&u1,&v1);
        for(int i=0;i<4;i++){
            float q[4]={i==1?x+vw:0,i==3?y+vh:0,i==0?x:w,i==2?y:h};
            if(i<2?w-vw<2:h-vh<2)continue;
            ov_quad(OV_ART_BORDER,q[0],q[1],q[2],q[3],(u0+(u1-u0)*q[0]/w)/bw,(v0+(v1-v0)*q[1]/h)/bh,(u0+(u1-u0)*q[2]/w)/bw,(v0+(v1-v0)*q[3]/h)/bh,0xFFFFFF,1);}
        float s=h/720.f;                                            /* the picture's edge: a soft shadow */
        for(int i=3;i>0;i--)ov_rect(x-i*3*s,y-i*3*s,x+vw+i*3*s,y+vh+i*3*s,0,0.3f);
    }
    ov_gl_end();
}
/* The chat pop-up over the running game: 5 s, fading in and out. */
static void ov_toast(int cw,int ch)
{
    static int shown;static Uint32 t0;char nm[40],tx[80];int id=ov_mode?0:om_toast(nm,sizeof nm,tx,sizeof tx);
    if(!id){shown=0;return;}
    if(id!=shown){shown=id;t0=SDL_GetTicks();fprintf(stderr,"[ONLINE] chat pop-up\n");}
    Uint32 age=(Uint32)SDL_GetTicks()-t0;
    float s=ch/720.f,a=age<200?age/200.f:age>OM_TOAST_MS?0:age>OM_TOAST_MS-500?(OM_TOAST_MS-age)/500.f:1;if(s<0.6f)s=0.6f;
    Od o={s,(cw-OD_TOAST_W*s)/2,ch/28.f};
    ov_gl_begin(cw,ch);ov_alpha=a*0.92f;
    od_toast(&o,nm,tx);
    ov_gl_end();ov_alpha=1;
}
static void ov_draw(int cw,int ch)
{
    ov_gl_begin(cw,ch);
    ov_rect(0,0,(float)cw,(float)ch,0,160/255.f);                         /* dim: black, alpha 160 */
    if(ov_mode==4){
        float s=cw*0.70f/600;if(s>ch*1.10f/600)s=ch*1.10f/600;
        Od o={s,(cw-600*s)/2,(ch-330*s)/2};od_netlost(&o,net_stage,net_sel,net_name,net_waited,net_left);
    }else if(ov_mode==1||ov_mode==3){int rs=ov_mode==3;
        const char *msg=rs?"RESTART NOW?":"QUIT THE GAME?";
        float dw=cw*0.70f;if(dw>ch*1.10f)dw=ch*1.10f;float s=dw/600.f,dh=330*s,dx=(cw-dw)/2,dy=(ch-dh)/2;
        ov_frame(dx,dy,dx+dw,dy+dh,s);
        {float h=74*s,ww=ov_art_h[OV_ART_WORDMARK]>0?h*ov_art_w[OV_ART_WORDMARK]/ov_art_h[OV_ART_WORDMARK]:0,total=h*0.95f+ww;
         ov_brand(dx+(dw-total)/2,dy+16*s,h);}
        {float pw=ov_text_w(0,msg,34*s)+80*s;ov_plate(dx+(dw-pw)/2,dy+108*s,dx+(dw+pw)/2,dy+152*s,msg,s);}
        float bw=170*s,bh=46*s,by=dy+186*s,bx=dx+dw/2;
        for(int i=0;i<2;i++){float x0=i?bx+14*s:bx-bw-14*s;ov_button(x0,by,x0+bw,by+bh,i?"YES":rs?"LATER":"NO",ov_qsel==i,s);}
        ov_hints(dx+30*s,dx+dw-30*s,dy+dh-42*s,24*s,"SELECT","BACK","Left/Right and Enter, or Esc.",s);
    }else{
        float dw=cw*0.92f;if(dw>ch*1.25f)dw=ch*1.25f;float s=dw/760.f,dh=600*s;
        if(dh>ch*0.96f){dh=ch*0.96f;s=dh/600.f;dw=760*s;}
        float dx=(cw-dw)/2,dy=(ch-dh)/2,x0=dx+30*s,x1=dx+dw-30*s,y=dy+108*s,rh=385*s/IT_CLOSE;
        ov_frame(dx,dy,dx+dw,dy+dh,s);
        ov_brand(dx+18*s,dy+12*s,78*s);
        Od o={s,dx,dy};od_tabs(&o,354,ov_page,ov_page==PG_ONLINE?om_sel()<0:ov_tabs);
        if(ov_page==PG_EXTRAS)od_extras(&o,ov_tabs?-1:ov_ex);else if(ov_page){OmPage p;om_fill(&p);od_online(&o,&p);}else{
        for(int i=0;i<IT_CLOSE;i++){char buf[128];snprintf(buf,sizeof buf,"%s",set_text(i));
            ov_option(x0,y,x1,y+rh-6*s,SET_LABEL[i],buf,i==ov_sel&&!ov_tabs,set_disabled(i),s);y+=rh;}
        {float bw=250*s,by=y+8*s,bh=40*s;
         ov_button(x0,by,x0+bw,by+bh,"CLOSE MENU",ov_sel==IT_CLOSE&&!ov_tabs,s);
         ov_button(x1-bw,by,x1,by+bh,ov_armed?"PRESS AGAIN TO QUIT":"QUIT GAME",ov_sel==IT_QUIT&&!ov_tabs,s);}
        ov_hints(x0,x1,dy+dh-34*s,24*s,"CHANGE","CLOSE","Arrows or D-pad: choose and change.  Tab, or LB / RB: next page.  F1 or Esc closes.",s);}
    }
    ov_flush();
    {   /* RECOMP_OVERLAY_SHOT=<path>: each drawn overlay frame is also saved as <path>-<n>.ppm (for checking its look) */
        const char *shot=getenv("RECOMP_OVERLAY_SHOT");static int shots;
        if(shot&&*shot&&shots<20){
            unsigned char *px=malloc((size_t)cw*ch*3);char path[4096];FILE *fp;
            snprintf(path,sizeof path,"%s-%d.ppm",shot,++shots);
            if(px&&(fp=fopen(path,"wb"))){
                glBindFramebuffer(GL_READ_FRAMEBUFFER,0);glReadBuffer(GL_BACK);   /* what the overlay just drew on */
                glPixelStorei(GL_PACK_ALIGNMENT,1);glReadPixels(0,0,cw,ch,GL_RGB,GL_UNSIGNED_BYTE,px);
                fprintf(fp,"P6\n%d %d\n255\n",cw,ch);
                for(int y=ch-1;y>=0;y--)fwrite(px+(size_t)y*cw*3,1,(size_t)cw*3,fp);
                fclose(fp);}
            free(px);}
    }
    /* hand the backend its state back: everything is re-bound by the next draw */
    glDisable(GL_BLEND);glBindBuffer(GL_ARRAY_BUFFER,vbo);glBindVertexArray(vao);
    program=0;state_valid=0;bound_framebuffer=~0u;viewport_w=viewport_h=0;pack_invalidate_bindings(0);for(int i=0;i<4;i++)bound_samplers[i]=~0u;
}
extern void xbox_time_pause_begin(void),xbox_time_pause_end(void),xa2_set_muted(int);
/* item 27: as backend_d3d11.c quit_open/quit_close: the guest clocks stop and the sound is muted while an overlay is up */
static void ov_set_page(int p){ov_page=p;ov_tabs=0;ov_armed=0;if(p==PG_ONLINE)om_open();}
/* An online game runs on under the menu: the others are playing it too. */
static void ov_open(int m){if(!ov_mode){ov_paused=!netplay_on();if(ov_paused){xbox_time_pause_begin();xa2_set_muted(1);}fprintf(stderr,"[GL-OVERLAY] %s\n",ov_paused?"pause":"open, the online game runs on");}
    ov_mode=m;ov_qsel=0;ov_armed=0;if(m==2){ov_sel=0;ov_set_page(netplay_on()||netplay_lobby_state()?1:ov_page);}nhl_input_block=1;}
static void ov_close(void){if(ov_mode){if(ov_paused){xa2_set_muted(0);xbox_time_pause_end();}ov_paused=0;fprintf(stderr,"[GL-OVERLAY] resume\n");}ov_mode=0;nhl_input_block=0;next_present_ns=0;}
static void ov_quit(const char *why){fprintf(stderr,"[GL-OVERLAY] quit: %s\n",why);fflush(stderr);exit(0);}
extern unsigned char hitz_fd_inherited[1024];   /* main_linux.c */
static void ov_restart(void)
{   /* settings.ini is written on every change; shut down like exit() would, then exec ourselves */
    char *buf=NULL;size_t n=0,cap=0;FILE *f=fopen("/proc/self/cmdline","rb");
    if(f){int c;while((c=fgetc(f))!=EOF){if(n+1>=cap){cap=cap?cap*2:4096;buf=realloc(buf,cap);}buf[n++]=(char)c;}fclose(f);}
    if(!buf||!n){fprintf(stderr,"[GL-OVERLAY] restart: no cmdline, closing menu\n");free(buf);ov_close();return;}
    buf[n]=0;int argc=0;for(size_t i=0;i<n;i++)if(!buf[i])argc++;
    char **av=calloc((size_t)argc+1,sizeof *av);{size_t i=0;for(int a=0;a<argc;a++){av[a]=buf+i;i+=strlen(buf+i)+1;}}
    fprintf(stderr,"[GL-OVERLAY] restart: relaunching %s\n",av[0]);fflush(stdout);fflush(stderr);
    hitz_gl_pack_shutdown();hitz_linux_performance_shutdown();
    /* The game's other threads run on until the exec (sound, pads, files): take only the window away here, not SDL's
     * sound under the sound thread, and let the exec close every file at once. Not the ones that were open before
     * we started: an AppImage stays mounted only while its pipe is open, and we run from inside it. */
#ifdef __ANDROID__
    for(int i=0;i<env_injected_n;i++)unsetenv(env_injected[i]);
    extern void hitz_android_restart(void);hitz_android_restart();   /* another activity opens the app again: no exec there */
#endif
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    for(int fd=3;fd<1024;fd++){int fl=fcntl(fd,F_GETFD);if(fl>=0&&!hitz_fd_inherited[fd])fcntl(fd,F_SETFD,fl|FD_CLOEXEC);}
    if(ov_cwd[0]&&chdir(ov_cwd)){}
    for(int i=0;i<env_injected_n;i++)unsetenv(env_injected[i]);   /* child re-reads settings.ini */
    execv("/proc/self/exe",av);
    fprintf(stderr,"[GL-OVERLAY] restart: exec failed, exiting\n");fflush(stderr);_exit(1);
}
static void ov_settings_close(void){ov_close();}   /* item 27: no option needs a restart (mode 3 / ov_restart unused) */
enum{OV_UP,OV_DOWN,OV_LEFT,OV_RIGHT,OV_OK,OV_BACK,OV_YES,OV_NO,OV_TAB};
static int ov_from_pad;        /* the action being handled is a button on controller 1 */
extern int netplay_conn_screen(char *name,size_t n,int *waited,int *left);extern void netplay_conn_choice(int c);
/* Opens, refreshes and closes the connection screen as netplay.c says; every frame, and while the game is held. */
static void net_poll(void)
{
    char nm[40]="";int w=0,l=0,st=netplay_conn_screen(nm,sizeof nm,&w,&l);
    if(!st){if(ov_mode==4)ov_close();return;}
    if(ov_mode!=4){
        if(ov_mode)ov_close();                        /* any other menu gives way */
        net_sel=0;
        fprintf(stderr,"[ONLINE] connection screen: %s\n",st==2?"the other player left":st==3?"the games are loading":"waiting for the other player");
        ov_open(4);
    }else if(st!=net_stage)net_sel=0;
    net_stage=st;net_waited=w;net_left=l;snprintf(net_name,sizeof net_name,"%s",nm);
}
static void net_action(int a)
{
    if(a==OV_LEFT||a==OV_UP)net_sel=0;else if(a==OV_RIGHT||a==OV_DOWN)net_sel=1;else if(a==OV_TAB)net_sel^=1;
    else if(a==OV_OK){
        if(net_stage>=2&&net_sel){om_leave();return;}
        fprintf(stderr,"[ONLINE] connection screen: %s\n",net_stage==2?"play on alone":net_stage==3?"keep waiting":net_sel?"stop waiting":"keep waiting");
        if(net_stage!=3)netplay_conn_choice(net_sel?2:1);}
}
/* The ONLINE page. pad: from controller 1. */
static void online_action(int a,int pad)
{
    int r=OM_STAY;
    if(om_sel()<0){                                   /* on the tabs */
        if(a==OV_LEFT||a==OV_RIGHT){ov_set_page(od_next_page(ov_page,a==OV_LEFT?-1:1));ov_tabs=1;}else if(a==OV_DOWN||a==OV_OK)om_set_sel(0);
        return;}
    switch(a){case OV_UP:r=om_action(OM_UP);break;case OV_DOWN:r=om_action(OM_DOWN);break;case OV_LEFT:r=om_action(OM_LEFT);break;
    case OV_RIGHT:r=om_action(OM_RIGHT);break;case OV_OK:r=om_action(pad?OM_PAD_A:OM_ENTER);break;}
    if(r==OM_CLOSE)ov_close();
}
/* Its typing: 1 when the key was a character, Backspace, Del or Ctrl+V for the selected row. Letters follow the
 * keyboard's layout; the shifted signs are the US ones. */
static int online_type(const SDL_Event *e)
{
#ifdef HITZ_SDL3
    SDL_Keymod mod=e->key.mod;int shift=(mod&SDL_KMOD_SHIFT)!=0,ctrl=(mod&SDL_KMOD_CTRL)!=0,caps=(mod&SDL_KMOD_CAPS)!=0;
#else
    int mod=e->key.keysym.mod,shift=(mod&KMOD_SHIFT)!=0,ctrl=(mod&KMOD_CTRL)!=0,caps=(mod&KMOD_CAPS)!=0;
#endif
    int k=(int)HITZ_KEYSYM(*e),ch=0;
    static const char pl[]="`-=[]\\;',./1234567890",sh[]="~_+{}|:\"<>?!@#$%^&*()";const char *c;
    if(om_sel()<0)return 0;
    if(k==SDLK_F2){if(!e->key.repeat)om_action(OM_PHONE);return 1;}
    if(k==SDLK_BACKSPACE){om_action(OM_BACKSPACE);return 1;}
    if(k==SDLK_DELETE){om_action(OM_CLEAR);return 1;}
    if(!om_editing())return 0;
    if(ctrl){if(k=='v'&&!e->key.repeat){char *t=SDL_GetClipboardText();if(t){om_paste(t);SDL_free(t);}}return k=='v';}
    if(k>='a'&&k<='z')ch=shift!=caps?k-32:k;
    else if(k>=32&&k<127){ch=k;if(shift&&(c=strchr(pl,k))!=NULL)ch=sh[c-pl];}
    else if(k>=(int)SDLK_KP_1&&k<=(int)SDLK_KP_9)ch='1'+k-(int)SDLK_KP_1;
    else if(k==(int)SDLK_KP_0)ch='0';else if(k==(int)SDLK_KP_PERIOD)ch='.';
    if(!ch)return 0;
    om_char(ch);return 1;
}
static int ov_tab_back;   /* LB: the tab before */
static void ov_action(int a)
{
    if(ov_mode==4){net_action(a);return;}
    if(ov_mode==3){   /* restart prompt: same keys/buttons as the quit prompt */
        if(a==OV_LEFT||a==OV_RIGHT||a==OV_TAB||a==OV_UP||a==OV_DOWN)ov_qsel^=1;
        else if(a==OV_OK){if(ov_qsel)ov_restart();ov_close();}
        else if(a==OV_YES)ov_restart();
        else if(a==OV_NO||a==OV_BACK)ov_close();
        return;
    }
    if(ov_mode==1){
        if(a==OV_LEFT||a==OV_RIGHT||a==OV_TAB||a==OV_UP||a==OV_DOWN)ov_qsel^=1;
        else if(a==OV_OK){if(ov_qsel)ov_quit("Yes in the quit prompt");ov_close();}
        else if(a==OV_YES)ov_quit("Y in the quit prompt");
        else if(a==OV_NO||a==OV_BACK)ov_close();
        return;
    }
    int n;
    if(a==OV_TAB){ov_set_page(od_next_page(ov_page,ov_tab_back?-1:1));return;}
    if(ov_page==PG_ONLINE&&a!=OV_BACK){online_action(a,ov_from_pad);return;}
    if(ov_tabs&&a!=OV_BACK){                          /* the cursor is on the tabs */
        if(a==OV_LEFT||a==OV_RIGHT){ov_set_page(od_next_page(ov_page,a==OV_LEFT?-1:1));if(ov_page==PG_ONLINE)om_set_sel(-1);else ov_tabs=1;}else if(a==OV_UP){ov_tabs=0;ov_sel=IT_QUIT;ov_ex=EX_COUNT-1;}else if(a==OV_DOWN||a==OV_OK){ov_tabs=0;ov_sel=0;ov_ex=0;}
        return;}
    if(ov_page==PG_EXTRAS&&a!=OV_BACK){
        if(a==OV_UP){if(ov_ex)ov_ex--;else ov_tabs=1;}else if(a==OV_DOWN)ov_ex=(ov_ex+1)%EX_COUNT;
        else if(a==OV_LEFT||a==OV_RIGHT||a==OV_OK)nhl_ex_step(ov_ex,a==OV_LEFT?-1:1,cfg_put_s);
        return;}
    if(a==OV_UP&&ov_sel==0){ov_tabs=1;ov_armed=0;return;}
    switch(a){
    case OV_UP:ov_armed=0;do ov_sel=(ov_sel+SET_ITEMS-1)%SET_ITEMS;while(set_disabled(ov_sel));break;
    case OV_DOWN:ov_armed=0;do ov_sel=(ov_sel+1)%SET_ITEMS;while(set_disabled(ov_sel));break;
    case OV_LEFT:case OV_RIGHT:if((n=set_count(ov_sel))>0)set_put(ov_sel,(set_get(ov_sel)+(a==OV_LEFT?n-1:1))%n);break;
    case OV_OK:
        if(ov_sel==IT_CLOSE)ov_settings_close();
        else if(ov_sel==IT_QUIT){if(ov_armed)ov_quit("quit chosen in the settings overlay");ov_armed=1;}
        else if((n=set_count(ov_sel))>0)set_put(ov_sel,(set_get(ov_sel)+1)%n);
        break;
    case OV_BACK:ov_settings_close();break;
    }
}
/* 1 = the event belongs to the overlay (the game does not see it) */
static int ov_event(const SDL_Event *e)
{
    if(e->type==SDL_KEYDOWN){SDL_Keycode k=HITZ_KEYSYM(*e);
#ifdef __ANDROID__
        if(k==SDLK_AC_BACK)k=SDLK_F1;   /* the device's Back button or gesture: the settings */
#endif
        if(!ov_mode){if(e->key.repeat)return 0;if(k==SDLK_ESCAPE){ov_open(1);return 1;}if(k==SDLK_F1){ov_open(2);return 1;}return 0;}
        if(ov_mode==4&&(k==SDLK_ESCAPE||k==SDLK_F1))return 1;   /* the connection screen wants an answer */
        if(k==SDLK_ESCAPE){if(ov_mode==2)ov_settings_close();else ov_close();return 1;}
        if(k==SDLK_F1){if(ov_mode==2)ov_settings_close();else if(ov_mode==3)ov_close();else ov_open(2);return 1;}
        if(ov_mode==2&&ov_page==PG_ONLINE&&online_type(e))return 1;
        if(e->key.repeat&&(k==SDLK_RETURN||k==SDLK_KP_ENTER)&&ov_mode==2&&ov_page==PG_ONLINE)return 1;
        switch(k){case SDLK_UP:ov_action(OV_UP);break;case SDLK_DOWN:ov_action(OV_DOWN);break;case SDLK_LEFT:ov_action(OV_LEFT);break;
        case SDLK_RIGHT:ov_action(OV_RIGHT);break;case SDLK_TAB:ov_action(OV_TAB);break;case SDLK_RETURN:case SDLK_KP_ENTER:case SDLK_SPACE:ov_action(OV_OK);break;
        case SDLK_y:ov_action(OV_YES);break;case SDLK_n:ov_action(OV_NO);break;}
        return 1;
    }
    if(e->type==SDL_KEYUP)return ov_mode!=0;
    /* Pad shortcut for F1: hold Back, press Start. The pad driver hides that Start from the game. */
    {static int pad_back=0;
     if(e->type==SDL_CONTROLLERBUTTONUP&&HITZ_PADBUTTON(*e)==SDL_CONTROLLER_BUTTON_BACK){pad_back=0;return 0;}
     if(e->type==SDL_CONTROLLERBUTTONDOWN){
        if(HITZ_PADBUTTON(*e)==SDL_CONTROLLER_BUTTON_BACK){pad_back=1;return 0;}
        if(HITZ_PADBUTTON(*e)==SDL_CONTROLLER_BUTTON_START&&pad_back){
            if(ov_mode==4)return 1;
            if(ov_mode==2)ov_settings_close();else if(ov_mode==3)ov_close();else ov_open(2);
            return 1;}
     }}
    if(ov_mode&&e->type==SDL_CONTROLLERBUTTONDOWN){
        ov_from_pad=1;
        switch(HITZ_PADBUTTON(*e)){case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:if(ov_mode==2){ov_tab_back=HITZ_PADBUTTON(*e)==SDL_CONTROLLER_BUTTON_LEFTSHOULDER;ov_action(OV_TAB);ov_tab_back=0;}break;
        case SDL_CONTROLLER_BUTTON_Y:if(ov_mode==2&&ov_page==PG_ONLINE)om_action(OM_PHONE);break;
        case SDL_CONTROLLER_BUTTON_X:if(ov_mode==2&&ov_page==PG_ONLINE&&om_sel()>=0)om_action(OM_BACKSPACE);break;
        case SDL_CONTROLLER_BUTTON_DPAD_UP:ov_action(OV_UP);break;case SDL_CONTROLLER_BUTTON_DPAD_DOWN:ov_action(OV_DOWN);break;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT:ov_action(OV_LEFT);break;case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:ov_action(OV_RIGHT);break;
        case SDL_CONTROLLER_BUTTON_A:ov_action(OV_OK);break;case SDL_CONTROLLER_BUTTON_B:case SDL_CONTROLLER_BUTTON_START:if(ov_mode!=4)ov_action(OV_BACK);break;}
        ov_from_pad=0;
        return 0;   /* the pad driver still tracks its state; the game sees neutral pads */
    }
    return 0;
}
static void ov_blit_frame(Target *r,int w,int h)
{
    int vw,vh;nhl_pic_screen(w,h);nhl_pic_fit(w,h,&vw,&vh);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER,0);bound_framebuffer=~0u;glDisable(GL_SCISSOR_TEST);glColorMask(1,1,1,1);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);state_valid=0;
    ov_border(w,h,vw,vh);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,0);bound_framebuffer=~0u;
    glBindFramebuffer(GL_READ_FRAMEBUFFER,smaa_shown(r));glBlitFramebuffer(0,0,PXW(r->w),PXH(r->h),(w-vw)/2,(h+vh)/2,(w+vw)/2,(h-vh)/2,GL_COLOR_BUFFER_BIT,GL_LINEAR);
}
/* Dev-only on-screen FPS HUD. All fields (FPS, CPU, GPU, draws) refresh
 * together every ~500 ms (2 Hz averaged) — not every frame.
 * Gated by RECOMP_GL_FPS_OVERLAY=1; compiled out of NHL_RELEASE builds.
 * Does not pause the game (unlike F1/Esc overlays). */
#ifndef NHL_RELEASE
static int ov_fps_hud_on=-1;
static char ov_fps_line[160];
static int ov_fps_line_ready;
static uint64_t ov_fps_win_t0,ov_fps_win_flips,ov_fps_win_draws;
static uint64_t ov_fps_refresh_ticks(void){return SDL_GetPerformanceFrequency()/2;}
static int ov_fps_overlay_enabled(void)
{
    if(ov_fps_hud_on<0){
        const char *v=getenv("RECOMP_GL_FPS_OVERLAY");
        ov_fps_hud_on=v&&atoi(v)!=0;
        if(ov_fps_hud_on)fprintf(stderr,"[GL] FPS overlay on (RECOMP_GL_FPS_OVERLAY)\n");
    }
    return ov_fps_hud_on>0;
}
static void ov_fps_rebuild_line(float fps,int cpu,int gpu,int draws)
{
    if(fps<=0.f)return;
    if(cpu>=0&&gpu>=0)
        snprintf(ov_fps_line,sizeof ov_fps_line,"FPS %.1f  CPU %d%%  GPU %d%%  draws %d",
                 fps,cpu,gpu,draws);
    else if(cpu>=0)
        snprintf(ov_fps_line,sizeof ov_fps_line,"FPS %.1f  CPU %d%%  draws %d",fps,cpu,draws);
    else
        snprintf(ov_fps_line,sizeof ov_fps_line,"FPS %.1f  draws %d",fps,draws);
    ov_fps_line_ready=1;
}
static void ov_fps_hud_set(float fps,int cpu,int gpu,int draws)
{
    (void)fps;(void)cpu;(void)gpu;(void)draws;
}
static void ov_draw_fps_hud(int cw,int ch)
{
    uint64_t now=SDL_GetPerformanceCounter();
    uint64_t period=ov_fps_refresh_ticks();
    if(!ov_fps_win_t0){ov_fps_win_t0=now;ov_fps_win_flips=0;ov_fps_win_draws=0;}
    ov_fps_win_flips++;
    ov_fps_win_draws+=draws;
    if(now-ov_fps_win_t0>=period){
        double secs=(double)(now-ov_fps_win_t0)/(double)SDL_GetPerformanceFrequency();
        float avg=secs>0.0?(float)(ov_fps_win_flips/secs):0.f;
        int dpf=ov_fps_win_flips?(int)((ov_fps_win_draws+ov_fps_win_flips/2)/ov_fps_win_flips):0;
        int cpu=-1,gpu=-1;
        hitz_linux_performance_sample(&cpu,&gpu);
        if(avg>0.f)ov_fps_rebuild_line(avg,cpu,gpu,dpf);
        ov_fps_win_t0=now;ov_fps_win_flips=0;ov_fps_win_draws=0;
    }
    if(!ov_fps_line_ready)return;
    ov_gl_init();
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER,0);bound_framebuffer=~0u;
    glViewport(0,0,cw,ch);
    glDisable(GL_DEPTH_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_CULL_FACE);glDisable(GL_SCISSOR_TEST);
    glColorMask(1,1,1,1);glEnable(GL_BLEND);glBlendEquation(GL_FUNC_ADD);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(ov_prog);glUniform2f(ov_usz,(float)cw,(float)ch);
    glUniform1i(glGetUniformLocation(ov_prog,"tx"),0);
    glActiveTexture(GL_TEXTURE0);glBindSampler(0,0);glBindVertexArray(ov_vao);glBindBuffer(GL_ARRAY_BUFFER,ov_vbo);
    ov_n=0;ov_cur=1;ov_sw=(float)cw;ov_sh=(float)ch;
    float px=ch*0.035f;if(px<18.f)px=18.f;if(px>36.f)px=36.f;
    float pad=px*0.35f,tw=ov_text_w(1,ov_fps_line,px),th=px*1.15f;
    float x0=pad,y0=pad,x1=x0+tw+pad*2.f,y1=y0+th+pad;
    if(x1>cw-pad){px=ov_fit(1,ov_fps_line,px,cw-3.f*pad);tw=ov_text_w(1,ov_fps_line,px);th=px*1.15f;x1=x0+tw+pad*2.f;y1=y0+th+pad;}
    ov_rect(x0,y0,x1,y1,0x0A0A0E,0.65f);
    ov_text(1,ov_fps_line,px,x0+pad,x1-pad,(y0+y1)/2.f,0,0xFFE082);
    ov_flush();
    glDisable(GL_BLEND);glBindBuffer(GL_ARRAY_BUFFER,vbo);glBindVertexArray(vao);
    program=0;state_valid=0;viewport_w=viewport_h=0;pack_invalidate_bindings(0);
    for(int i=0;i<4;i++)bound_samplers[i]=~0u;
}
#else
static int ov_fps_overlay_enabled(void){return 0;}
static void ov_fps_hud_set(float fps,int cpu,int gpu,int draws){(void)fps;(void)cpu;(void)gpu;(void)draws;}
static void ov_draw_fps_hud(int cw,int ch){(void)cw;(void)ch;}
#endif
static void events(void);
/* The game is paused here while an overlay is open, as in backend_d3d11.c. */
static void ov_pause(Target *r)
{
    int shot=getenv("RECOMP_OVERLAY_SHOT")!=NULL;
    const char *hv=getenv("RECOMP_OVERLAY_HOLD_MS");Uint32 hold=hv?(Uint32)atoi(hv):0,t0=SDL_GetTicks();   /* test only: auto-close */
    while(ov_mode&&ov_paused){om_poll();if(ov_mode==2&&ov_page==PG_ONLINE)om_tick();if(hold&&SDL_GetTicks()-t0>hold){ov_close();break;}int w,h;SDL_GL_GetDrawableSize(window,&w,&h);
        if(r)ov_blit_frame(r,w,h);else{glBindFramebuffer(GL_DRAW_FRAMEBUFFER,0);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);}
        ov_draw(w,h);SDL_GL_SwapWindow(window);SDL_Delay(8);events();
        if(shot&&ov_mode)SDL_Delay(1);}
    if(aniso_dirty)state_valid=0;
}
/* The GPU thread between passes (overrides/xbox_memory_layout.c): an online game held for the other player draws no
 * frames, so the connection screen is kept up to date, over the last picture, from here. */
static Target *net_pic;static Uint32 net_last_flip;
static void ov_net_idle(void)
{
    static Uint32 last;Uint32 now;
    if(!window||!netplay_on())return;
    now=(Uint32)SDL_GetTicks();
    if(now-net_last_flip<200||now-last<30)return;
    last=now;net_poll();
    if(ov_mode==4)events();
    if(ov_mode!=4)return;
    int w,h;SDL_GL_GetDrawableSize(window,&w,&h);
    if(net_pic)ov_blit_frame(net_pic,w,h);else{glBindFramebuffer(GL_DRAW_FRAMEBUFFER,0);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);}
    ov_draw(w,h);SDL_GL_SwapWindow(window);
}
#ifndef NHL_RELEASE
/* Developers: RECOMP_OVERLAY_KEYS="<ms>:<key>,<ms>:<key>,..." presses keys (SDL's names, or one character) that long
 * after the start, to drive the menus in a test; RECOMP_OVERLAY_KEYS_ONLINE is for an online game. Each is used once,
 * not again after the restart into or out of a game. */
static void ov_test_keys(void)
{
    static char *p;static int on=-1;
    if(on<0){const char *nm=netplay_on()?"RECOMP_OVERLAY_KEYS_ONLINE":"RECOMP_OVERLAY_KEYS",*v=getenv(nm);
        on=v&&*v;if(on){p=strdup(v);unsetenv(nm);}}
    while(on&&p&&*p&&SDL_GetTicks()>=strtoul(p,NULL,10)){
        char *k=strchr(p,':');char nm[32];size_t n=0;SDL_Event e;
        if(!k){on=0;return;}
        for(k++;*k&&(*k!=','||!n)&&n+1<sizeof nm;)nm[n++]=*k++;
        nm[n]=0;p=*k==','?k+1:k;
        memset(&e,0,sizeof e);e.type=SDL_KEYDOWN;HITZ_KEYSYM(e)=SDL_GetKeyFromName(nm);
        if(!ov_event(&e))fprintf(stderr,"[GL-OVERLAY] test key %s: not taken\n",nm);}
}
#endif

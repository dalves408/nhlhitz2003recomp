/* One straight pixel program per effect. nv2a.frag interprets the register combiners: loops over the stages and an
 * array of 16 registers indexed at run time, which desktop compilers fold away and phone compilers mostly do not
 * (54 ms a frame on a Mali-G57 where this takes a few). Here the same arithmetic is written out for one combiner
 * setup, in the interpreter's order, with the unused stages, textures and registers left out. The alpha test is
 * part of the setup too: a program without `discard` lets the graphics chip skip hidden pixels before they are shaded.
 * tests/rc_glsl_test.c draws both and compares. */
#include <stdarg.h>
enum { RC_KEY_WORDS=37 };       /* 0..3 control, stage program, final 0 and 1; 4..35 eight stages of 4; 36 these: */
enum { RCV_AFUNC=7, RCV_ATEST=8, RCV_WARP=16, RCV_CLEAR=32, RCV_PLAIN=64, RCV_CLIP=128 };

typedef struct { char *s; size_t n,cap; } RcText;
static void rc_put(RcText *t,const char *f,...)
{
    va_list a;int n;
    if(t->n>=t->cap)return;
    va_start(a,f);n=vsnprintf(t->s+t->n,t->cap-t->n,f,a);va_end(a);
    t->n+=n>0?(size_t)n:0;
}

/* One combiner input: register, colour or alpha, and the input mapping (mapin in nv2a.frag). Register 0 reads zero,
 * which makes it a constant: 0, 1, -1 or a half. `*k` gets that constant; 9 means "not a constant". */
static void rc_input(char *o,size_t n,uint32_t b,int alpha,float *k)
{
    static const float zero[8]={0,1,-1,1,-.5f,.5f,0,0};
    unsigned r=b&15,m=b>>5&7;char v[24];
    *k=9;
    if(!r){*k=zero[m];snprintf(o,n,"%s(%.1f)",alpha?"float":"vec3",zero[m]);return;}
    snprintf(v,sizeof v,"r%u.%s",r,alpha?(b&0x10?"a":"b"):(b&0x10?"aaa":"rgb"));
    switch(m){
    case 0:snprintf(o,n,"max(%s,0.0)",v);break;
    case 1:snprintf(o,n,"(1.0-clamp(%s,0.0,1.0))",v);break;
    case 2:snprintf(o,n,"(2.0*max(%s,0.0)-1.0)",v);break;
    case 3:snprintf(o,n,"(1.0-2.0*max(%s,0.0))",v);break;
    case 4:snprintf(o,n,"(max(%s,0.0)-0.5)",v);break;
    case 5:snprintf(o,n,"(0.5-max(%s,0.0))",v);break;
    case 6:snprintf(o,n,"%s",v);break;
    default:snprintf(o,n,"(-%s)",v);break;
    }
}
static void rc_product(char *o,size_t n,uint32_t a,uint32_t b,int alpha,int dot)
{
    char x[64],y[64];float i,j;const char *t=alpha?"float":"vec3";
    rc_input(x,sizeof x,a,alpha,&i);rc_input(y,sizeof y,b,alpha,&j);
    if(i==0||j==0)snprintf(o,n,"%s(0.0)",t);
    else if(dot)snprintf(o,n,"vec3(dot(%s,%s))",x,y);
    else if(i==1)snprintf(o,n,"%s",y);
    else if(j==1)snprintf(o,n,"%s",x);
    else snprintf(o,n,"%s*%s",x,y);
}
static const char *rc_scale(unsigned m)
{
    switch(m&0x38){
    case 0x08:return "clamp(%s-0.5,-1.0,1.0)";
    case 0x10:return "clamp((%s)*2.0,-1.0,1.0)";
    case 0x18:return "clamp((%s-0.5)*2.0,-1.0,1.0)";
    case 0x20:return "clamp((%s)*4.0,-1.0,1.0)";
    case 0x30:return "clamp((%s)*0.5,-1.0,1.0)";
    default:return "clamp(%s,-1.0,1.0)";
    }
}
static void rc_scaled(RcText *t,const char *decl,const char *v,unsigned m)
{rc_put(t,"%s",decl);rc_put(t,rc_scale(m),v);rc_put(t,";\n");}

/* The alpha of register 12 is the only thing a stage's multiplexer looks at. */
static void rc_stage(RcText *t,const uint32_t *w,unsigned s,unsigned flags)
{
    uint32_t icw=w[0],aicw=w[1],ocw=w[2],aocw=w[3];
    unsigned fl=ocw>>12,afl=aocw>>12;
    unsigned dab=ocw>>4&15,dcd=ocw&15,dms=ocw>>8&15,eab=aocw>>4&15,ecd=aocw&15,ems=aocw>>8&15;
    char p[160];
    rc_put(t," {\n r1=unpackc(stg[%u].x); r2=unpackc(stg[%u].y);\n",2*(flags&0x10?s:0)+1,2*(flags&0x100?s:0)+1);
    if((dms&&fl&4)||(ems&&afl&4))
        rc_put(t,flags&1?" bool mux=r12.a>=0.5;\n":" bool mux=(int(float(r12.a)*255.0+HAIR)&1)!=0;\n");
    if(dab||dms){rc_product(p,sizeof p,icw>>24,icw>>16,0,fl&2);rc_put(t," vec3 pab=%s;\n",p);}
    if(dcd||dms){rc_product(p,sizeof p,icw>>8,icw,0,fl&1);rc_put(t," vec3 pcd=%s;\n",p);}
    if(eab||ems){rc_product(p,sizeof p,aicw>>24,aicw>>16,1,0);rc_put(t," float qab=%s;\n",p);}
    if(ecd||ems){rc_product(p,sizeof p,aicw>>8,aicw,1,0);rc_put(t," float qcd=%s;\n",p);}
    if(dab)rc_scaled(t," vec3 ab=","pab",fl);
    if(dcd)rc_scaled(t," vec3 cd=","pcd",fl);
    if(dms){rc_put(t," vec3 sum=%s;\n",fl&4?"mux?pcd:pab":"pab+pcd");rc_scaled(t," vec3 ms=","sum",fl);}
    if(eab)rc_scaled(t," float aab=","qab",afl);
    if(ecd)rc_scaled(t," float acd=","qcd",afl);
    if(ems){rc_put(t," float asum=%s;\n",afl&4?"mux?qcd:qab":"qab+qcd");rc_scaled(t," float ams=","asum",afl);}
    if(dab){rc_put(t," r%u.rgb=ab;\n",dab);if(fl&0x80)rc_put(t," r%u.a=ab.z;\n",dab);}
    if(dcd){rc_put(t," r%u.rgb=cd;\n",dcd);if(fl&0x40)rc_put(t," r%u.a=cd.z;\n",dcd);}
    if(dms)rc_put(t," r%u.rgb=ms;\n",dms);
    if(eab)rc_put(t," r%u.a=aab;\n",eab);
    if(ecd)rc_put(t," r%u.a=acd;\n",ecd);
    if(ems)rc_put(t," r%u.a=ams;\n",ems);
    rc_put(t," }\n");
}

/* malloc'ed source, or NULL. */
static char *rc_fragment_source(const uint32_t *k)
{
    static const char *const test[8]={"false","a<r","a==r","a<=r","a>r","a!=r","a>=r","true"};
    RcText t={malloc(32768),0,32768};
    unsigned n=k[0]&255,flags=k[0]>>8,sp=k[1],v=k[36],i,j;
    if(!t.s)return NULL;
    if(n>8)n=8;
    rc_put(&t,"#version 330 core\n#ifdef HITZ_GLES\nprecision mediump float;\n#define HI highp\n#define HAIR 0.2\n#else\n#define HI\n#define HAIR 0.0\n#endif\n"
        "in vec4 v_color,v_d1; in HI vec4 v_tc[4]; in float v_fog; out vec4 fragColor;\n"
        "uniform uvec4 hdr2,stg[16]; uniform HI vec4 uvs[4]; uniform vec4 fogc; uniform HI float aref,iceclear;\n"
        "uniform sampler2D tx0,tx1,tx2,tx3;\n"
        "vec4 unpackc(uint c){return vec4(float((c>>16)&255u),float((c>>8)&255u),float(c&255u),float(c>>24))/255.0;}\n"
        "HI vec2 at(HI vec4 c,HI vec4 s){return c.xy/(c.w!=0.0?c.w:1.0)*s.xy;}\n");
    if(v&RCV_WARP)rc_put(&t,"HI float wide_u(HI float u){\n"
        " HI float s=1.0/(iceclear>-1.0?-iceclear:-1.0-iceclear);\n"
        " if(iceclear>-1.0){HI float t=clamp((u-0.211)/0.664,0.0,1.0);if(u<0.211)return u*s;\n"
        "  return u+(s-1.0)*(0.211*(2.0*t*t*t-3.0*t*t+1.0)+0.664*(t*t*t-2.0*t*t+t));}\n"
        " u=0.5+(u-0.5)*s;if (u >= 0.0 && u <= 1.0) return u; HI float d = u < 0.0 ? -u : u - 1.0; d = dot(textureLod(tx0, vec2(0.01, 0.01), 0.0).rgb, vec3(1.0, 1.0, 1.0)) < 0.3 ? abs(mod(d + 0.075, 0.15) - 0.075) : d * min(0.25, 0.0833 / max(s - 1.0, 0.01)); return u < 0.0 ? d : 1.0 - d;}\n"
        "vec4 wide_movie(HI vec2 uv) {\n"
        "const HI vec2 part = vec2(0.625, 0.9375);\n"
        "bool boxed = iceclear <= -3.0;\n"
        "HI float s = 1.0 / (boxed ? -3.0 - iceclear : -2.0 - iceclear), z = boxed ? 1.32 : 1.0, e = 0.022, top = boxed ? 0.125 : 0.004;\n"
        "HI vec2 q = 0.5 + (uv / part - 0.5) * vec2(s, 1.0) / z;\n"
        "HI float d = max(e - q.x, q.x - 1.0 + e);\n"
        "if (d <= 0.0) return textureLod(tx0, q * part, 0.0);\n"
        "HI float x = q.x < 0.5 ? e + 0.6 * d : 1.0 - e - 0.6 * d, r = 0.35 * d, m = max(0.5 * (s / z - 1.0) + e, 0.02);\n"
        "vec4 sum = vec4(0, 0, 0, 0);\n"
        "HI float n = fract(52.983 * fract(dot(floor(q * vec2(1706.0, 960.0)), vec2(0.06711, 0.00584)))) - 0.5;\n"
        "for (int i = -3; i <= 3; i++) for (int j = -2; j <= 2; j++)\n"
        "sum += textureLod(tx0, clamp(vec2(x + (float(i) + n) * r / 3.0, q.y + (float(j) + n) * r / 2.0), vec2(e, top), vec2(1.0 - e, 1.0 - top)) * part, 0.0)\n"
        "* float((4 - abs(i)) * (3 - abs(j)));\n"
        "sum /= 144.0;\n"
        "return vec4(sum.rgb * (1.0 - 0.7 * smoothstep(0.0, m, d)), sum.a);\n"
        "}\n");
    rc_put(&t,"void main(){\n");
    if(v&RCV_PLAIN){
        rc_put(&t,v&RCV_WARP?" vec4 o=v_color*(iceclear<=-2.0?wide_movie(v_tc[0].xy*uvs[0].xy):texture(tx0,vec2(wide_u(v_tc[0].x),v_tc[0].y)*uvs[0].xy));\n"
            :" vec4 o=v_color*texture(tx0,v_tc[0].xy*uvs[0].xy);\n");
    }else{
        rc_put(&t," vec4 r1=vec4(0.0),r2=vec4(0.0),r3=vec4(fogc.rgb,v_fog),r4=v_color,r5=v_d1,r6=vec4(0.0),r7=vec4(0.0),"
            "r12=vec4(0.0),r13=vec4(0.0),r14=vec4(0.0),r15=vec4(0.0);\n");
        for(i=0;i<4;i++){
            unsigned m=sp>>(i*5)&31;
            if(m==1||m==2){                         /* without a texture the white one is bound: no case of its own */
                if(!i&&v&RCV_WARP)rc_put(&t," vec4 r8=iceclear<=-2.0?wide_movie(v_tc[0].xy*uvs[0].xy):texture(tx0,at(vec4(wide_u(v_tc[0].x),v_tc[0].yzw),uvs[0]));\n");
                else rc_put(&t," vec4 r%u=texture(tx%u,at(v_tc[%u],uvs[%u]));\n",8+i,i,i,i);
            }else if(m==4)rc_put(&t," vec4 r%u=clamp(v_tc[%u],0.0,1.0);\n",8+i,i);
            else rc_put(&t," vec4 r%u=vec4(%s);\n",8+i,m==0?"0.0,0.0,0.0,1.0":m==3?"1.0":"0.0");
            if(m==5&&v&RCV_CLIP)for(j=0;j<4;j++)    /* clip planes kill the pixel */
                rc_put(&t," if(((hdr2.z>>%uu)&1u)!=0u?v_tc[%u][%u]>=0.0:v_tc[%u][%u]<0.0)discard;\n",i*4+j,i,j,i,j);
        }
        rc_put(&t," r12.a=%s;\n",sp&31?"r8.a":"1.0");
        for(i=0;i<n;i++)rc_stage(&t,k+4+4*i,i,flags);
        if(k[2]||k[3]){
            uint32_t f0=k[2],f1=k[3];unsigned ff=f1&255;char a[64],b[64],c[64],d[64];float x,ca,cb,cc;
            rc_put(&t," r1=unpackc(hdr2.x); r2=unpackc(hdr2.y);\n");
            rc_put(&t," r14=vec4(%s%s%s+%s%s,0.0);\n",ff&0x80?"clamp(":"",ff&0x40?"1.0-":"","r5.rgb",ff&0x20?"1.0-r12.rgb":"r12.rgb",ff&0x80?",0.0,1.0)":"");
            rc_input(a,sizeof a,f1>>24,0,&x);rc_input(b,sizeof b,f1>>16,0,&x);
            rc_put(&t," r15=vec4(%s*%s,0.0);\n",a,b);
            rc_input(a,sizeof a,f0>>24,0,&ca);rc_input(b,sizeof b,f0>>16,0,&cb);
            rc_input(c,sizeof c,f0>>8,0,&cc);rc_input(d,sizeof d,f0,0,&x);
            rc_put(&t," vec4 o; o.rgb=%s",d);
            if(ca==0){if(cc!=0)rc_put(&t,"+%s",c);}
            else if(ca==1){if(cb!=0)rc_put(&t,"+%s",b);}
            else{rc_put(&t,"+%s*(1.0-%s)",c,a);rc_put(&t,"+%s*%s",b,a);}
            rc_input(a,sizeof a,f1>>8,1,&x);rc_put(&t,";\n o.a=%s;\n",a);
        }else rc_put(&t," vec4 o=r12;\n");
        rc_put(&t," o=clamp(o,0.0,1.0);\n");
    }
    if(v&RCV_ATEST)rc_put(&t," {HI float a=floor(o.a*255.0+0.5),r=floor(aref+0.5); if(!(%s))discard;}\n",test[v&RCV_AFUNC]);
    if(v&RCV_CLEAR&&!(v&RCV_PLAIN))rc_put(&t," o.a*=1.0-iceclear;\n");
    rc_put(&t," fragColor=o;\n}\n");
    if(t.n>=t.cap){free(t.s);return NULL;}
    return t.s;
}

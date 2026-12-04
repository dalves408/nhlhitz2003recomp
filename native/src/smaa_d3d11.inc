/* SMAA Ultra (F1 / config.exe "Anti-aliasing" On), included by backend_d3d11.c.
 * Runs on the finished game image just before present_aspect() scales it to the window: luma edge
 * detection into a two-channel edge texture, blending weights from the precomputed area and search
 * textures, then neighbourhood blending into a texture of its own. The game's own render targets are
 * only read, never written, so nothing the game reads back changes. The shader and the two lookup
 * tables are the SMAA reference implementation (src/smaa, MIT, Jimenez et al.), built into the exe.
 * Settings: settings.ini [display] smaa=0/1 (RECOMP_SMAA overrides). */
#include "smaa/AreaTex.h"
#include "smaa/SearchTex.h"
#include "smaa/smaa_src.h"

static int s_smaa_fail;             /* setup failed once: stays off for this run */
static ID3D11VertexShader *s_smaa_vs[3];
static ID3D11PixelShader *s_smaa_ps[3];
static ID3D11SamplerState *s_smaa_lin, *s_smaa_pt;
static ID3D11Buffer *s_smaa_cb;
static ID3D11RasterizerState *s_smaa_rs;
static ID3D11BlendState *s_smaa_bs;
static ID3D11DepthStencilState *s_smaa_ds;
static ID3D11ShaderResourceView *s_smaa_area, *s_smaa_search;
static ID3D11Texture2D *s_smaa_tex[3];               /* edges, weights, result: the size of the game image */
static ID3D11ShaderResourceView *s_smaa_srv[3];
static ID3D11RenderTargetView *s_smaa_rtv[3];
static UINT s_smaa_w, s_smaa_h;

static const char k_smaa_head[] =
    "#define SMAA_PRESET_ULTRA 1\n"
    "#define SMAA_CUSTOM_SL 1\n"
    "#define SMAA_RT_METRICS g_rt\n"
    "cbuffer SmaaCB : register(b0) { float4 g_rt; };\n"
    "SamplerState LinearSampler : register(s0);\n"
    "SamplerState PointSampler : register(s1);\n"
    "#define SMAATexture2D(tex) Texture2D tex\n"
    "#define SMAATexturePass2D(tex) tex\n"
    "#define SMAASampleLevelZero(tex, coord) tex.SampleLevel(LinearSampler, coord, 0)\n"
    "#define SMAASampleLevelZeroPoint(tex, coord) tex.SampleLevel(PointSampler, coord, 0)\n"
    "#define SMAASampleLevelZeroOffset(tex, coord, offset) tex.SampleLevel(LinearSampler, coord, 0, offset)\n"
    "#define SMAASample(tex, coord) tex.Sample(LinearSampler, coord)\n"
    "#define SMAASamplePoint(tex, coord) tex.Sample(PointSampler, coord)\n"
    "#define SMAASampleOffset(tex, coord, offset) tex.Sample(LinearSampler, coord, offset)\n"
    "#define SMAAGather(tex, coord) tex.Gather(LinearSampler, coord, 0)\n"
    "#define SMAA_FLATTEN [flatten]\n"
    "#define SMAA_BRANCH [branch]\n";

static const char k_smaa_tail[] =
    "\nTexture2D colorTex : register(t0);\n"
    "Texture2D edgesTex : register(t1);\n"
    "Texture2D areaTex : register(t2);\n"
    "Texture2D searchTex : register(t3);\n"
    "Texture2D blendTex : register(t4);\n"
    "float4 fs_pos(uint id, out float2 uv) {\n"
    "  uv = float2((id << 1) & 2, id & 2);\n"
    "  return float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);\n"
    "}\n"
    "struct VE { float4 pos : SV_POSITION; float2 uv : TEXCOORD0; float4 o0 : TEXCOORD1; float4 o1 : TEXCOORD2; float4 o2 : TEXCOORD3; };\n"
    "VE edge_vs(uint id : SV_VertexID) {\n"
    "  VE o; float4 off[3]; o.pos = fs_pos(id, o.uv);\n"
    "  SMAAEdgeDetectionVS(o.uv, off); o.o0 = off[0]; o.o1 = off[1]; o.o2 = off[2]; return o;\n"
    "}\n"
    "float2 edge_ps(VE i) : SV_TARGET {\n"
    "  float4 off[3] = { i.o0, i.o1, i.o2 };\n"
    "  return SMAALumaEdgeDetectionPS(i.uv, off, colorTex);\n"
    "}\n"
    "struct VW { float4 pos : SV_POSITION; float2 uv : TEXCOORD0; float2 pix : TEXCOORD1; float4 o0 : TEXCOORD2; float4 o1 : TEXCOORD3; float4 o2 : TEXCOORD4; };\n"
    "VW weight_vs(uint id : SV_VertexID) {\n"
    "  VW o; float4 off[3]; o.pos = fs_pos(id, o.uv);\n"
    "  SMAABlendingWeightCalculationVS(o.uv, o.pix, off); o.o0 = off[0]; o.o1 = off[1]; o.o2 = off[2]; return o;\n"
    "}\n"
    "float4 weight_ps(VW i) : SV_TARGET {\n"
    "  float4 off[3] = { i.o0, i.o1, i.o2 };\n"
    "  return SMAABlendingWeightCalculationPS(i.uv, i.pix, off, edgesTex, areaTex, searchTex, float4(0, 0, 0, 0));\n"
    "}\n"
    "struct VN { float4 pos : SV_POSITION; float2 uv : TEXCOORD0; float4 o : TEXCOORD1; };\n"
    "VN blend_vs(uint id : SV_VertexID) {\n"
    "  VN o; o.pos = fs_pos(id, o.uv); SMAANeighborhoodBlendingVS(o.uv, o.o); return o;\n"
    "}\n"
    "float4 blend_ps(VN i) : SV_TARGET {\n"
    "  return float4(SMAANeighborhoodBlendingPS(i.uv, i.o, colorTex, blendTex).rgb, 1);\n"
    "}\n";

#define SMAA_REL(p, T) do { if (p) { T##_Release(p); (p) = NULL; } } while (0)

static void smaa_release_sized(void)
{
    int i;
    for (i = 0; i < 3; i++) {
        SMAA_REL(s_smaa_srv[i], ID3D11ShaderResourceView);
        SMAA_REL(s_smaa_rtv[i], ID3D11RenderTargetView);
        SMAA_REL(s_smaa_tex[i], ID3D11Texture2D);
    }
    s_smaa_w = s_smaa_h = 0;
}

static int smaa_lookup(UINT w, UINT h, DXGI_FORMAT fmt, const void *bytes, UINT pitch, ID3D11ShaderResourceView **srv)
{
    D3D11_TEXTURE2D_DESC td;
    D3D11_SUBRESOURCE_DATA sd;
    ID3D11Texture2D *t = NULL;
    HRESULT hr;
    memset(&td, 0, sizeof td);
    td.Width = w; td.Height = h; td.MipLevels = 1; td.ArraySize = 1; td.Format = fmt;
    td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_IMMUTABLE; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    sd.pSysMem = bytes; sd.SysMemPitch = pitch; sd.SysMemSlicePitch = 0;
    if (FAILED(ID3D11Device_CreateTexture2D(g.dev, &td, &sd, &t))) return 0;
    hr = ID3D11Device_CreateShaderResourceView(g.dev, (ID3D11Resource *)t, NULL, srv);
    ID3D11Texture2D_Release(t);                       /* the view keeps it */
    return SUCCEEDED(hr);
}

static int smaa_init(void)
{
    static const char *const vs_names[3] = { "edge_vs", "weight_vs", "blend_vs" };
    static const char *const ps_names[3] = { "edge_ps", "weight_ps", "blend_ps" };
    D3D11_SAMPLER_DESC sd;
    D3D11_BUFFER_DESC bd;
    D3D11_RASTERIZER_DESC rd;
    D3D11_BLEND_DESC blend;
    D3D11_DEPTH_STENCIL_DESC ds;
    size_t a = sizeof k_smaa_head - 1, b = sizeof smaa_src, c = sizeof k_smaa_tail - 1;
    char *src;
    int i, ok = 1;

    if (s_smaa_ps[2]) return 1;
    if (s_smaa_fail) return 0;
    s_smaa_fail = 1;
    src = (char *)malloc(a + b + c + 1);
    if (!src) return 0;
    memcpy(src, k_smaa_head, a); memcpy(src + a, smaa_src, b); memcpy(src + a + b, k_smaa_tail, c);
    src[a + b + c] = 0;
    for (i = 0; i < 3 && ok; i++) {
        ID3DBlob *vb = compile_hlsl_src(src, a + b + c, vs_names[i], "vs_5_0");
        ID3DBlob *pb = vb ? compile_hlsl_src(src, a + b + c, ps_names[i], "ps_5_0") : NULL;
        ok = vb && pb && SUCCEEDED(shader_create_vs(vb, &s_smaa_vs[i])) && SUCCEEDED(shader_create_ps(pb, &s_smaa_ps[i]));
        if (vb) ID3D10Blob_Release(vb);
        if (pb) ID3D10Blob_Release(pb);
    }
    free(src);
    if (!ok) goto failed;
    if (!smaa_lookup(AREATEX_WIDTH, AREATEX_HEIGHT, DXGI_FORMAT_R8G8_UNORM, areaTexBytes, AREATEX_PITCH, &s_smaa_area) ||
        !smaa_lookup(SEARCHTEX_WIDTH, SEARCHTEX_HEIGHT, DXGI_FORMAT_R8_UNORM, searchTexBytes, SEARCHTEX_PITCH, &s_smaa_search))
        goto failed;
    memset(&sd, 0, sizeof sd);
    sd.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
    if (FAILED(ID3D11Device_CreateSamplerState(g.dev, &sd, &s_smaa_lin))) goto failed;
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    if (FAILED(ID3D11Device_CreateSamplerState(g.dev, &sd, &s_smaa_pt))) goto failed;
    memset(&bd, 0, sizeof bd);
    bd.ByteWidth = 16; bd.Usage = D3D11_USAGE_DYNAMIC; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(ID3D11Device_CreateBuffer(g.dev, &bd, NULL, &s_smaa_cb))) goto failed;
    memset(&rd, 0, sizeof rd);
    rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; rd.DepthClipEnable = TRUE;
    if (FAILED(ID3D11Device_CreateRasterizerState(g.dev, &rd, &s_smaa_rs))) goto failed;
    memset(&blend, 0, sizeof blend);
    blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(ID3D11Device_CreateBlendState(g.dev, &blend, &s_smaa_bs))) goto failed;
    memset(&ds, 0, sizeof ds);
    ds.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO; ds.DepthFunc = D3D11_COMPARISON_ALWAYS;
    if (FAILED(ID3D11Device_CreateDepthStencilState(g.dev, &ds, &s_smaa_ds))) goto failed;
    s_smaa_fail = 0;
    logf_("SMAA: ready (Ultra)\n");
    return 1;
failed:
    logf_("SMAA: setup failed; anti-aliasing stays off\n");
    return 0;
}

static int smaa_sized(UINT w, UINT h)
{
    static const DXGI_FORMAT fmt[3] = { DXGI_FORMAT_R8G8_UNORM, DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_FORMAT_B8G8R8A8_UNORM };
    D3D11_TEXTURE2D_DESC td;
    int i;
    if (s_smaa_tex[2] && s_smaa_w == w && s_smaa_h == h) return 1;
    smaa_release_sized();
    for (i = 0; i < 3; i++) {
        memset(&td, 0, sizeof td);
        td.Width = w; td.Height = h; td.MipLevels = 1; td.ArraySize = 1; td.Format = fmt[i];
        td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
        if (FAILED(ID3D11Device_CreateTexture2D(g.dev, &td, NULL, &s_smaa_tex[i])) ||
            FAILED(ID3D11Device_CreateShaderResourceView(g.dev, (ID3D11Resource *)s_smaa_tex[i], NULL, &s_smaa_srv[i])) ||
            FAILED(ID3D11Device_CreateRenderTargetView(g.dev, (ID3D11Resource *)s_smaa_tex[i], NULL, &s_smaa_rtv[i]))) {
            smaa_release_sized();
            return 0;
        }
    }
    s_smaa_w = w; s_smaa_h = h;
    logf_("SMAA: %ux%u\n", w, h);
    return 1;
}

static void smaa_pass(int i, int target, int clear)
{
    static const float zero[4] = { 0, 0, 0, 0 };
    ID3D11DeviceContext *c = g.ctx;
    if (clear) c->lpVtbl->ClearRenderTargetView(c, s_smaa_rtv[target], zero);
    c->lpVtbl->OMSetRenderTargets(c, 1, &s_smaa_rtv[target], NULL);
    c->lpVtbl->VSSetShader(c, s_smaa_vs[i], NULL, 0);
    c->lpVtbl->PSSetShader(c, s_smaa_ps[i], NULL, 0);
    c->lpVtbl->Draw(c, 3, 0);
}

/* The anti-aliased copy of src (the game image, w x h pixels), or NULL when SMAA is off or failed. */
static ID3D11ShaderResourceView *smaa_apply(ID3D11ShaderResourceView *src, UINT w, UINT h)
{
    ID3D11DeviceContext *c = g.ctx;
    ID3D11ShaderResourceView *srv[5], *none[5] = { NULL, NULL, NULL, NULL, NULL };
    ID3D11SamplerState *samp[2];
    D3D11_MAPPED_SUBRESOURCE mp;
    D3D11_VIEWPORT vp;
    float rt[4];

    if (!s_smaa || !src || !w || !h || !smaa_init() || !smaa_sized(w, h)) return NULL;
    batch_flush();                                    /* queued game draws go first */
    rt[0] = 1.0f / (float)w; rt[1] = 1.0f / (float)h; rt[2] = (float)w; rt[3] = (float)h;
    if (FAILED(c->lpVtbl->Map(c, (ID3D11Resource *)s_smaa_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mp))) return NULL;
    memcpy(mp.pData, rt, sizeof rt);
    c->lpVtbl->Unmap(c, (ID3D11Resource *)s_smaa_cb, 0);

    vp.TopLeftX = vp.TopLeftY = 0; vp.Width = (float)w; vp.Height = (float)h; vp.MinDepth = 0; vp.MaxDepth = 1;
    c->lpVtbl->RSSetViewports(c, 1, &vp);
    c->lpVtbl->IASetInputLayout(c, NULL);
    c->lpVtbl->IASetPrimitiveTopology(c, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    c->lpVtbl->GSSetShader(c, NULL, NULL, 0);
    c->lpVtbl->VSSetConstantBuffers(c, 0, 1, &s_smaa_cb);
    c->lpVtbl->PSSetConstantBuffers(c, 0, 1, &s_smaa_cb);
    samp[0] = s_smaa_lin; samp[1] = s_smaa_pt;
    c->lpVtbl->PSSetSamplers(c, 0, 2, samp);
    c->lpVtbl->RSSetState(c, s_smaa_rs);
    c->lpVtbl->OMSetBlendState(c, s_smaa_bs, NULL, 0xFFFFFFFFu);
    c->lpVtbl->OMSetDepthStencilState(c, s_smaa_ds, 0);

    c->lpVtbl->OMSetRenderTargets(c, 0, NULL, NULL);
    c->lpVtbl->PSSetShaderResources(c, 0, 5, none);
    srv[0] = src;                                                      /* 1: edges from the picture */
    c->lpVtbl->PSSetShaderResources(c, 0, 1, srv);
    smaa_pass(0, 0, 1);
    c->lpVtbl->OMSetRenderTargets(c, 0, NULL, NULL);
    srv[0] = NULL; srv[1] = s_smaa_srv[0]; srv[2] = s_smaa_area; srv[3] = s_smaa_search;   /* 2: weights */
    c->lpVtbl->PSSetShaderResources(c, 0, 4, srv);
    smaa_pass(1, 1, 1);
    c->lpVtbl->OMSetRenderTargets(c, 0, NULL, NULL);
    srv[0] = src; srv[1] = NULL; srv[2] = NULL; srv[3] = NULL; srv[4] = s_smaa_srv[1];   /* 3: blend */
    c->lpVtbl->PSSetShaderResources(c, 0, 5, srv);
    smaa_pass(2, 2, 0);
    c->lpVtbl->OMSetRenderTargets(c, 0, NULL, NULL);
    c->lpVtbl->PSSetShaderResources(c, 0, 5, none);
    bind_invalidate();                                /* the bind cache no longer knows what is bound */
    constants_invalidate();
    return s_smaa_srv[2];
}

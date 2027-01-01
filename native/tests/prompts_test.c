/* prompts.c: which device's icons are in use, and every one of the game's pictures made for every device (built with the
 * address sanitizer on Linux, so a write outside a picture is found). The art here is a plain colour, not the player's. */
#undef NDEBUG
#include "../src/prompts.c"
#include "../src/borders.h"
#include <assert.h>

static int s_missing;
int nhl_keymap_key(int row) { static const int vk[] = { 0x26, 0x0D, 0x5A, 0x20, 0x10, 0x43, 0x6B, 0xA2 }; return vk[row & 7]; }
static uint32_t *art_load(const char *name, int *w, int *h)
{
    int i;
    uint32_t *p;
    if (s_missing) return NULL;
    if (!strcmp(name, "buttons.png")) { *w = 128 * NPB_COUNT; *h = 128 * 5; }
    else if (!strcmp(name, "keys.png")) { *w = 2048; *h = 2048; }
    else { *w = 1024; *h = 1280; }
    p = (uint32_t *)malloc((size_t)*w * *h * 4);
    assert(p);
    for (i = 0; i < *w * *h; i++) p[i] = 0xFF8040C0u;
    return p;
}
int main(void)
{
    static uint32_t own[512 * 512], icon_px[300 * 300];
    static unsigned char raw[256 * 256];
    int id, i, w, h, made = 0;

    /* Auto: what is plugged in, then what is used */
    nhl_prompts_init(art_load);
    assert(nhl_prompts_count() == NPS_COUNT + 1 && nhl_prompts == 0);
    assert(nhl_prompts_style(-1) == NPS_KEYBOARD && nhl_prompts_tick() && !nhl_prompts_tick());
    nhl_prompts_pad(0, NPS_PS5);
    assert(nhl_prompts_style(-1) == NPS_PS5 && nhl_prompts_tick());
    nhl_prompts_pad(1, NPS_SWITCHPRO);
    assert(nhl_prompts_style(-1) == NPS_PS5 && nhl_prompts_style(1) == NPS_SWITCHPRO && nhl_prompts_tick());
    nhl_prompts_used(1, NPS_SWITCHPRO);
    assert(nhl_prompts_style(-1) == NPS_SWITCHPRO && nhl_prompts_style(0) == NPS_PS5 && nhl_prompts_tick());
    nhl_prompts_used(0, NPS_KEYBOARD);
    assert(nhl_prompts_style(-1) == NPS_KEYBOARD && nhl_prompts_style(0) == NPS_KEYBOARD && nhl_prompts_style(1) == NPS_SWITCHPRO);
    nhl_prompts_used(1, NPS_SWITCHPRO);
    nhl_prompts_pad(1, -1);                         /* pulled out: the other one's */
    assert(nhl_prompts_style(-1) == NPS_PS5 && nhl_prompts_tick());
    nhl_prompts_pad(0, -1);
    assert(nhl_prompts_style(-1) == NPS_KEYBOARD);
    nhl_prompts_pad(7, NPS_PS4); nhl_prompts_used(0, 99);           /* nonsense is left out */
    assert(nhl_prompts_style(-1) == NPS_KEYBOARD);
    nhl_prompts_set(1 + NPS_JOYCON);                /* chosen in the menu: whatever is used */
    nhl_prompts_used(0, NPS_PS4);
    assert(nhl_prompts_style(-1) == NPS_JOYCON && nhl_prompts_style(2) == NPS_JOYCON);
    nhl_prompts_set(99);
    assert(nhl_prompts == 0);

    /* any other picture of the game stays */
    assert(!nhl_prompts_match(32, 32, 0x0E, raw, sizeof raw) && !nhl_prompts_match(256, 256, 0x0E, raw, sizeof raw));
    assert(!nhl_prompts_match(256, 256, 0x0E, raw, 100) && !nhl_prompts_match(32, 64, 0x0E, raw, sizeof raw));
    assert(!nhl_prompts_picture(0, own, &w, &h) && !nhl_prompts_picture(ART_N + 1, own, &w, &h));

    for (i = 0; i < 512 * 512; i++) own[i] = 0x80000000u | (uint32_t)i;
    for (i = 0; i < NPS_COUNT; i++) {
        nhl_prompts_set(1 + i);
        for (id = 1; id <= ART_N; id++) {
            const uint32_t *p = nhl_prompts_picture(id, own, &w, &h);
            if (i == NPS_XBOX) { assert(!p); continue; }            /* the game's own */
            assert(p && w == h && w >= 128 && w <= 1024);
            for (h = 0; h < w * w && !(p[h] >> 24); h++) { }
            assert(h < w * w);                                      /* something is in it */
            made++;
        }
        for (id = 0; id < NPB_COUNT; id++) {
            assert(nhl_prompts_icon(id, 300, icon_px) && nhl_prompts_icon(id, 7, icon_px));
        }
    }
    /* without the art the game's own icons stay */
    free(s_buttons.px); free(s_keys.px); free(s_padsheet[0].px); free(s_padsheet[1].px);
    memset(&s_buttons, 0, sizeof s_buttons); memset(&s_keys, 0, sizeof s_keys); memset(s_padsheet, 0, sizeof s_padsheet);
    s_padstyle[0] = s_padstyle[1] = -1; s_missing = 1;
    for (i = 0; i < NPS_COUNT; i++) {
        nhl_prompts_set(1 + i);
        for (id = 1; id <= ART_N; id++) assert(!nhl_prompts_picture(id, own, &w, &h));
        assert(!nhl_prompts_icon(NPB_A, 32, icon_px));
    }

    /* borders.c: a window-sized picture with the border, its middle left alone */
    {
        static uint32_t b[90 * 40], out[200 * 100];
        for (i = 0; i < 90 * 40; i++) b[i] = 0xFF6496C8u;
        nhl_border_compose(b, 90, 40, 200, 100, 120, 100, out);
        assert(out[0] == 0xFF6496C8u && out[199] == 0xFF6496C8u && !out[50 * 200 + 100] && !out[40] && out[39] != out[0] && (out[39] >> 24) == 255);
        memset(out, 0, sizeof out);
        nhl_border_compose(b, 90, 40, 200, 100, 200, 60, out);
        assert(out[100] == 0xFF6496C8u && out[99 * 200] == 0xFF6496C8u && !out[50 * 200]);
    }
    printf("prompts: ok, %d pictures\n", made);
    return 0;
}

/* TriFlash Skin - menu a icone (entry 0, tasto MENU) e Setup (entry 1): stessi comandi di Basic Skin.
 * Setup elenca l'albero delle impostazioni del Dock (sys->cfg_*); in testa "Main Mode", in mezzo "Skin & Layout". */
#include "cec_sdk.h"
#include "pal.h"
#include "assets.h"

#define F_SEL FSEL
#define F_NO  FNO

static cec_font_t F11, F14, F20;
static uint8_t s_setup;
static char s_nota[24]; static uint32_t s_notat;

static int tw(const cec_font_t *f, const char *s) { return font->width(f, s); }
static void tl(const cec_font_t *f, int y, int x, const char *s, uint16_t c) { font->text(f, y, x, s, c, CEC_BG_CANVAS); }
static void tr(const cec_font_t *f, int y, int x, const char *s, uint16_t c) { tl(f, y, x - tw(f, s), s, c); }
static void tc(const cec_font_t *f, int y, int x, const char *s, uint16_t c) { tl(f, y, x - tw(f, s) / 2, s, c); }
static void taglia(const cec_font_t *f, char *s, int w) { while (strlen(s) > 1 && tw(f, s) > w) s[strlen(s) - 1] = 0; }
static void rr(int y, int x, int w, int h, uint16_t c)
{
    gfx->fill(y, x + 2, w - 4, 1, c); gfx->fill(y + 1, x + 1, w - 2, 1, c);
    gfx->fill(y + 2, x, w, h - 4, c);
    gfx->fill(y + h - 2, x + 1, w - 2, 1, c); gfx->fill(y + h - 1, x + 2, w - 4, 1, c);
}
static void scheda(int y, int x, int w, int h, bool sel)
{
    int b = sel ? 2 : 1;
    rr(y, x, w, h, sel ? BLU : BORDO); rr(y + b, x + b, w - 2 * b, h - 2 * b, sel ? F_SEL : F_NO);
}
static void testa(const char *t, const char *dx)
{
    gfx->canvas_open(0, 240, 20, 48, NERO);
    tl(&F20, 22, 9, t, BIA); tr(&F11, 27, 232, dx, GRI);
    gfx->fill(45, 3, 234, 1, LIN);
    gfx->canvas_flush();
}
static void piede(const char *t)
{
    gfx->canvas_open(0, 240, 302, 320, CARTA);
    tc(&F11, 305, 120, s_nota[0] ? s_nota : t, s_nota[0] ? AMBRA : CHI);
    gfx->canvas_flush();
}

/* ==================== menu a icone ==================== */
#define FISSE 5
static int16_t s_n, s_sel;
static uint8_t s_ent[60];                  /* indici di dk->entry_info delle app nel menu */
static bool s_host;

static void menu_leggi(void)
{
    cec_launch_t l; int n = dk->entry_count();
    s_host = dk->version >= 8 && dk->host() == CEC_HOST_RADIO;     /* aperto dal ricevitore: solo le app per la radio */
    s_n = 0;
    for (int i = 0; i < n && i < 255 && s_n < (int)sizeof s_ent; i++) {
        if (!dk->entry_info(i, &l) || l.where != 1 || !strcmp(l.pkg, "TriFlash Skin") || !strcmp(l.name, "CEC Radio")) continue;
        s_ent[s_n++] = (uint8_t)i;
    }
    if (!s_host) s_n += FISSE;
}
static void cella(int i)
{
    static const char *const NOME[FISSE] = { "Setup", "Apps", "Radio", "Repeater", "About" };
    static const uint32_t IC[FISSE][2] = { { ASSET_I_SET_OFF, ASSET_I_SET_LEN }, { ASSET_I_APP_OFF, ASSET_I_APP_LEN }, { ASSET_I_RAD_OFF, ASSET_I_RAD_LEN },
                                           { ASSET_I_REP_OFF, ASSET_I_REP_LEN }, { ASSET_I_INF_OFF, ASSET_I_INF_LEN } };
    int p = i % 9, x = 3 + p % 3 * 79, y = 50 + p / 3 * 83; bool sel = i == s_sel; char b[18];
    int fis = s_host ? 0 : FISSE;
    gfx->canvas_open(x, x + 76, y, y + 76, NERO);
    if (i < s_n) {
        scheda(y, x, 76, 76, sel);
        dk_sprintf(b, sizeof b, "%d", p + 1); tl(&F11, y + 4, x + 5, b, sel ? BLU : GRI);
        cec_launch_t l;
        if (i < fis) dk_sprintf(b, sizeof b, "%s", NOME[i]);
        else if (dk->entry_info(s_ent[i - fis], &l)) dk_sprintf(b, sizeof b, "%s", l.name); else b[0] = 0;
        taglia(&F14, b, 70); tc(&F14, y + 56, x + 38, b, sel ? BIA : CHI);
    }
    gfx->canvas_flush();
    if (i >= s_n) return;
    if (i < fis) gfx->asset_img(y + 10, x + 16, 44, 44, IC[i][0], IC[i][1]);
    else dk->entry_tile(s_ent[i - fis], y + 10, x + 16, 44, false);
}
static void menu_tutto(void)
{
    char b[12]; int pg = s_sel / 9;
    dk_sprintf(b, sizeof b, "%d/%d", pg + 1, s_n ? (s_n + 8) / 9 : 1);
    testa(s_host ? "Radio apps" : "Menu", b);
    gfx->fill(48, 0, 240, 254, NERO);
    for (int i = pg * 9; i < pg * 9 + 9; i++) if (i < s_n) cella(i);
    piede("MENU open  -  1-9 pick  -  EXIT back");
}
static void menu_vai(int v)
{
    int o = s_sel; if (v == o || !s_n) return;
    s_sel = (int16_t)v;
    if (v / 9 != o / 9) menu_tutto(); else { cella(o); cella(v); }
}
static void menu_apri(void)
{
    static const uint8_t SCR[FISSE] = { CEC_SCR_MENU, CEC_SCR_APPS, CEC_SCR_RADIO, CEC_SCR_REPEATER, CEC_SCR_ABOUT };
    int fis = s_host ? 0 : FISSE;
    if (!s_n) return;
    dk_log("abc menu: open %d", s_sel);
    if (s_sel < fis) dk->screen_open(SCR[s_sel], 0); else dk->entry_start(s_ent[s_sel - fis], 0);
}
static int cifra(uint8_t k)
{
    static const uint8_t K[9] = { K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9 };
    for (int i = 0; i < 9; i++) if (K[i] == k) return i;
    return -1;
}
static void menu_tasto(uint8_t k, uint8_t ev)
{
    int c = cifra(k);
    if (k == K_EXIT) { dk->quit(); return; }
    if (!s_n) return;
    if (k == K_RIGHT) menu_vai((s_sel + 1) % s_n);
    else if (k == K_LEFT) menu_vai((s_sel + s_n - 1) % s_n);
    else if (k == K_DOWN) menu_vai(s_sel + 3 < s_n ? s_sel + 3 : s_sel % 3);
    else if (k == K_UP) { int v = s_sel - 3; if (v < 0) { v = s_sel % 3; while (v + 3 < s_n) v += 3; } menu_vai(v); }
    else if (ev != EV_PRESS) return;
    else if (k == K_MENU) menu_apri();
    else if (c >= 0 && s_sel / 9 * 9 + c < s_n) { menu_vai(s_sel / 9 * 9 + c); menu_apri(); }
}

/* ==================== Setup ==================== */
#define RIGHE 9
#define R_MODO 0                           /* righe della radice: 0 Main Mode, 1..6 gruppi 0..5, 7 Skin & Layout, poi gruppi 6.. */
#define R_SKIN 7
static uint8_t s_p[7], s_rig[7], s_off[7], s_d, s_num, s_pelle;   /* percorso, riga e inizio per livello, profondita', righe, in "Skin & Layout" */
static char s_buf[32], s_tit[26]; static uint8_t s_ed;             /* s_ed: 1 = numero sulla riga, 2 = tastiera del Dock */
static cec_input_req_t s_req;

static int gruppo(int r) { return r < R_SKIN ? r - 1 : r - 2; }    /* riga della radice -> indice nell'albero */
static int riga_di(int g) { return g < 6 ? g + 1 : g + 2; }
static int conta(void)
{
    cec_cfg_t c; int n = 0; uint8_t p[7];
    if (s_pelle) return dk->cfg_count();
    if (s_d) { if (sys->cfg_info(s_p, s_d, &c)) return 0; return c.n; }
    for (p[0] = 0; p[0] < 40 && !sys->cfg_info(p, 1, &c); p[0]++) n++;
    return n + 2;
}
/* percorso della riga r nel livello di adesso; falso = riga senza nodo (Main Mode, Skin & Layout) */
static bool nodo(int r, cec_cfg_t *c)
{
    if (s_pelle || (!s_d && (r == R_MODO || r == R_SKIN))) return false;
    s_p[s_d] = (uint8_t)(s_d ? r : gruppo(r));
    return !sys->cfg_info(s_p, s_d + 1, c);
}
static const char *const MODI[5] = { "FM", "AM", "DSB", "CW", "FCW" };
static bool vfo_ora(int *v, cec_vfo_cfg_t *c) { cec_radio_info_t r; skin->radio(&r); *v = r.cur % 3; return !radio->vfo_get(*v, c); }

/* nome e valore di una riga; torna 1 se il valore si cambia con < > , 2 se si apre */
static int leggi(int r, char *n, char *v)
{
    cec_cfg_t c;
    n[0] = v[0] = 0;
    if (s_pelle) {
        cec_cfg_item_t it; if (!dk->cfg_item(r, &it)) return 0;
        dk_sprintf(n, 26, "%s", it.label);
        const char *o = it.opts; int k = dk->cfg_get(r), j = 0;
        while (o && *o && k) if (*o++ == '|') k--;
        while (o && *o && *o != '|' && j < 24) v[j++] = *o++;
        v[j] = 0;
        if (r == dk->cfg_find("colors")) dk_sprintf(v, 26, "%s", NOMI_COL[s_pal]);   /* il kit tiene solo 47 lettere di scelte */
        return 1;
    }
    if (!s_d && r == R_MODO) { int k; cec_vfo_cfg_t f; dk_sprintf(n, 26, "Main Mode"); if (vfo_ora(&k, &f)) dk_sprintf(v, 26, "%s", MODI[f.mod % 5]); return 1; }
    if (!s_d && r == R_SKIN) { dk_sprintf(n, 26, "Skin & Layout"); return 2; }
    if (!nodo(r, &c)) return 0;
    dk_sprintf(n, 26, "%s", c.name);
    if (c.type == CEC_CFG_OPT) { const char *l = c.label; while (*l == ' ') l++; dk_sprintf(v, 26, "%s", l); return 1; }
    if (c.type == CEC_CFG_EDIT) sys->cfg_text(s_p, s_d + 1, v);
    return 2;
}
static void riga(int i)                                        /* i = 0..8 sullo schermo */
{
    int r = s_off[s_d] + i, y = 50 + i * 28; char n[26], v[34], b[6]; bool sel = r == s_rig[s_d];
    gfx->canvas_open(0, 234, y, y + 28, NERO);
    if (r < s_num) {
        int t = leggi(r, n, v);
        scheda(y, 3, 228, 25, sel);
        dk_sprintf(b, sizeof b, "%d", r + 1); tr(&F11, y + 7, 21, b, sel ? BLU : GRI);
        if (sel && s_ed == 1) dk_sprintf(v, sizeof v, "%s_", s_buf);
        taglia(&F14, v, 128);
        int xv = 224;
        if (sel && t == 1) { tr(&F14, y + 4, 224, ">", AMBRA); xv = 212; tl(&F14, y + 4, 203 - tw(&F14, v), "<", AMBRA); }
        if (v[0]) tr(&F14, y + 4, xv, v, sel ? AMBRA : CHI);
        else if (t == 2) tr(&F14, y + 4, 224, ">", sel ? BLU : GRI);
        taglia(&F14, n, (v[0] ? xv - tw(&F14, v) - (sel && t == 1 ? 14 : 6) : 208) - 29);
        tl(&F14, y + 4, 29, n, sel ? BIA : TESTO);
    }
    gfx->canvas_flush();
}
static void barra(void)
{
    gfx->fill(50, 234, 6, 250, NERO);
    if (s_num <= RIGHE) return;
    gfx->fill(50, 235, 3, 249, CARTA);
    gfx->fill(50 + 249 * s_off[s_d] / s_num, 235, 3, 249 * RIGHE / s_num, BLU);
}
static void set_piede(void)
{
    piede(s_ed == 1 ? "0-9 *  type  -  < del  -  MENU save  -  EXIT" : s_d || s_pelle ? "</> change  -  MENU open  -  # first" : "MENU open  -  1-9 pick  -  EXIT home");
}
static void set_testa(void)
{
    char b[14];
    if (!s_d && !s_pelle) { dk_sprintf(b, sizeof b, "%d/%d", s_rig[0] + 1, s_num); testa("Setup", b); }
    else testa(s_tit, "EXIT back");
}
static void set_tutto(void)
{
    cec_cfg_t c;
    s_num = (uint8_t)conta();
    if (s_pelle) dk_sprintf(s_tit, sizeof s_tit, "Skin & Layout");
    else if (s_d && !sys->cfg_info(s_p, s_d, &c)) dk_sprintf(s_tit, sizeof s_tit, "%s", c.name);
    if (s_rig[s_d] >= s_num) s_rig[s_d] = s_num ? (uint8_t)(s_num - 1) : 0;
    if (s_rig[s_d] < s_off[s_d]) s_off[s_d] = s_rig[s_d];
    if (s_rig[s_d] >= s_off[s_d] + RIGHE) s_off[s_d] = (uint8_t)(s_rig[s_d] - RIGHE + 1);
    set_testa();
    gfx->fill(48, 0, 240, 2, NERO); gfx->fill(300, 0, 240, 2, NERO);
    for (int i = 0; i < RIGHE; i++) riga(i);
    barra(); set_piede();
}
static void nota(const char *s) { dk_sprintf(s_nota, sizeof s_nota, "%s", s); s_notat = dk->millis(); set_piede(); }
static void scegli(int r)
{
    int o = s_rig[s_d], f = s_off[s_d];
    if (r == o) return;
    s_rig[s_d] = (uint8_t)r;
    if (r < f || r >= f + RIGHE) { s_off[s_d] = (uint8_t)(r < f ? r : r - RIGHE + 1); for (int i = 0; i < RIGHE; i++) riga(i); barra(); }
    else { riga(o - f); riga(r - f); }
    if (!s_d && !s_pelle) set_testa();
}
/* d = +1 / -1; 0 = primo valore */
static void cambia(int d)
{
    int r = s_rig[s_d], e = 0; cec_cfg_t c;
    if (s_pelle) {
        cec_cfg_item_t it; if (!dk->cfg_item(r, &it)) return;
        int n = 1; for (const char *o = it.opts; o && *o; o++) n += *o == '|';
        e = dk->cfg_set(r, d ? (dk->cfg_get(r) + n + d) % n : 0);
        uint8_t p = s_pal; colori(); if (p != s_pal) { gfx->fill(20, 0, 240, 300, NERO); set_tutto(); }
    } else if (!s_d && r == R_MODO) {
        int v; cec_vfo_cfg_t f; if (!vfo_ora(&v, &f)) return;
        f.mod = (uint8_t)(d ? (f.mod + 5 + d) % 5 : 0); e = radio->vfo_set(v, &f, CEC_VF_MOD);
    } else {
        if (!nodo(r, &c) || c.type != CEC_CFG_OPT || !c.n) return;
        cec_cfgmeta_t m; bool ok = !sys->cfg_meta(s_p, s_d + 1, &m);
        if (ok && m.flags & CEC_CFGF_RUN) { nota("MENU opens the list"); return; }
        e = sys->cfg_set(s_p, s_d + 1, d ? (c.cur + c.n + d) % c.n : 0);
    }
    dk_log("abc setup: set %d.%d = %d", s_d, r, e);
    if (e) nota("Not possible here");
    s_num = (uint8_t)conta();
    for (int i = 0; i < RIGHE; i++) riga(i);                   /* un valore puo' cambiarne altri */
}
static void apri(void)
{
    int r = s_rig[s_d]; cec_cfg_t c;
    if (s_pelle || (!s_d && r == R_MODO)) return;
    if (!s_d && r == R_SKIN) { s_pelle = 1; s_d = 1; s_rig[1] = s_off[1] = 0; set_tutto(); return; }
    if (!nodo(r, &c)) return;
    cec_cfgmeta_t m; memset(&m, 0, sizeof m); sys->cfg_meta(s_p, s_d + 1, &m);
    if (c.type == CEC_CFG_SUB) {
        if (!c.n) { nota("Empty"); return; }
        if (s_d < 5) { s_d++; s_rig[s_d] = s_off[s_d] = 0; set_tutto(); }
    } else if (c.type == CEC_CFG_ACT || m.flags & CEC_CFGF_RUN) {
        int e = sys->cfg_run(s_p, s_d + 1); dk_log("abc setup: run = %d", e);
        if (e) nota(e == -2 ? "Transmitting" : "Not possible here");
    } else if (c.type == CEC_CFG_EDIT) {
        if (sys->cfg_text(s_p, s_d + 1, s_buf) < 0) s_buf[0] = 0;
        if (m.edit == 1) { s_ed = 1; riga(r - s_off[s_d]); set_piede(); return; }
        dk_sprintf(s_tit, sizeof s_tit, "%s", c.name);
        s_req = (cec_input_req_t){ .title = s_tit, .buf = s_buf, .max = (uint16_t)(m.maxlen && m.maxlen < sizeof s_buf ? m.maxlen + 1 : 24), .flags = !strcmp(c.name, "Callsign") ? CEC_TI_UPPER | CEC_TI_NOSPACE : 0 };
        if (!dk->text_input(&s_req)) s_ed = 2;
    }
}
static void salva(void)
{
    cec_cfg_t c; s_ed = 0;
    if (!nodo(s_rig[s_d], &c)) return;
    int e = sys->cfg_edit(s_p, s_d + 1, s_buf); dk_log("abc setup: edit %s = %d", c.name, e);
    set_tutto(); nota(e ? "Not a valid value" : "Saved");
}
static void numero(uint8_t k)                                  /* cifre sulla riga: * mette il separatore del valore */
{
    int l = strlen(s_buf), c = k == K_0 ? 0 : cifra(k) + 1; static char sep; static uint8_t nuovo = 1;
    if (nuovo) { sep = strchr(s_buf, '.') ? '.' : strchr(s_buf, '-') ? '-' : strchr(s_buf, ' ') ? ' ' : '.'; }
    if (k == K_EXIT) { s_ed = 0; nuovo = 1; set_tutto(); return; }
    if (k == K_MENU) { nuovo = 1; salva(); return; }
    if (k == K_LEFT) { if (l) s_buf[l - 1] = 0; nuovo = 0; }
    else if (k == K_STAR || k == K_0 || c > 0) {
        if (nuovo) l = 0;                                      /* la prima cifra comincia da capo */
        nuovo = 0;
        if (l < 20) { s_buf[l] = k == K_STAR ? sep : (char)('0' + c); s_buf[l + 1] = 0; }
    } else return;
    riga(s_rig[s_d] - s_off[s_d]);
}
static void set_tasto(uint8_t k, uint8_t ev)
{
    int r = s_rig[s_d], c = cifra(k);
    if (s_ed == 1) { if (ev == EV_PRESS || k == K_LEFT) numero(k); return; }
    if (k == K_DOWN) { if (s_num) scegli((r + 1) % s_num); return; }
    if (k == K_UP) { if (s_num) scegli((r + s_num - 1) % s_num); return; }
    if (k == K_RIGHT || k == K_LEFT) { cambia(k == K_RIGHT ? 1 : -1); return; }
    if (ev != EV_PRESS) return;
    if (k == K_EXIT) { if (!s_d) { dk->quit(); return; } s_d--; s_pelle = 0; set_tutto(); }
    else if (k == K_MENU) apri();
    else if (k == K_HASH) cambia(0);
    else if (c >= 0 && c < s_num) { scegli(c); apri(); }
}
static void set_inizio(void)
{
    uint32_t a = dk->launch_arg();
    if (a & CEC_MENU_NODE) {                                   /* ritorno da una voce aperta con cfg_run: stessa riga */
        int d = CEC_MENU_NODE_DEPTH(a); if (d > 6) d = 0;
        for (int i = 0; i < d; i++) { s_p[i] = CEC_MENU_NODE_PATH(a, i); s_rig[i] = (uint8_t)(i ? s_p[i] : riga_di(s_p[i])); s_off[i] = s_rig[i] >= RIGHE ? (uint8_t)(s_rig[i] - RIGHE + 1) : 0; }
        s_d = (uint8_t)(d ? d - 1 : 0);
    } else if ((a & 0xFF) && (a & 0xFF) < 40) { s_p[0] = (uint8_t)((a & 0xFF) - 1); s_rig[0] = (uint8_t)riga_di(s_p[0]); s_d = 1; }
}

/* ==================== comune ==================== */
static void key(uint8_t ev, uint8_t k)
{
    if (ev != EV_PRESS && ev != EV_REPEAT) return;
    if (s_setup) set_tasto(k, ev); else menu_tasto(k, ev);
}
static void tick(void)
{
    if (s_nota[0] && s_ed != 2 && dk->millis() - s_notat > 2000u) { s_nota[0] = 0; set_piede(); }
}
static void event(uint32_t e, uint32_t a)
{
    if (e != CEC_AE_INPUT_DONE || s_ed != 2) return;
    s_ed = 0; gfx->clear(NERO); gfx->std_status_bar(false);
    if (a) salva(); else set_tutto();
}
static const cec_app_cb_t CB = { .key = key, .tick = tick, .event = event };

const void *dock_main(int entry)
{
    dk_modules();
    font->open_std(&F11, CEC_FONT_S11); font->open_std(&F14, CEC_FONT_S14); font->open_std(&F20, CEC_FONT_S20);
    s_setup = entry == 1; colori();
    gfx->clear(NERO); gfx->std_status_bar(false);
    if (s_setup) { set_inizio(); set_tutto(); dk_log("abc setup: %d rows depth %d", s_num, s_d); }
    else { menu_leggi(); menu_tutto(); dk_log("abc menu: %d", s_n); }
    return &CB;
}

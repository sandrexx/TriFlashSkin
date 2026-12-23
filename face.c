/* TriFlash Skin - schermata principale: A, B e C uguali, uno sotto l'altro (IZ8UYT, GPL v3 come il kit CEC Dock).
 *   y   0..19  barra di stato del Dock
 *   y  20..202 tre righe da 61 px
 *   y 203..233 fascia: GPS / nominativo, spettro audio, segnale digitale
 *   y 234..250 RADIO SCOPE INFO
 *   y 251..319 pagina
 * draw() segna solo che cosa e' cambiato; tick() ridisegna un pezzo per volta (il Dock vuole callback brevi). */
#include "cec_sdk.h"
#include "pal.h"
#include "assets.h"

#define ROSSO RGB565(200, 40, 40)

#define RY(v)   (20 + 61 * (v))
#define FY      203
#define TY      234
#define PY      251
enum { D_R0 = 1, D_FAS = 8, D_TAB = 16, D_PAG = 32, D_STA = 64, D_GAP = 128, D_TUTTO = 255 };
enum { P_RADIO = 0, P_SCOPE = 1, P_INFO = 2 };

static cec_font_t F11, F14, F20, N38;
static uint8_t s_dirty, s_pag, s_met;      /* s_met: righe col solo misuratore da rifare */
static int8_t s_sel = -1;                  /* riquadro scelto, -1 = nessuno */
static uint32_t s_selt, s_tm, s_tf, s_ts;
static uint8_t s_rx = 9, s_tx, s_lev;      /* riga che riceve (9 = nessuna), sta trasmettendo, livello */
static uint8_t s_raw, s_af, s_cur = 9;
static bool s_open;
static char s_nota[16]; static uint32_t s_notat;
static uint32_t s_dvseq, s_scseq;
static uint8_t s_span = 2;                 /* scope: 0 100, 1 200, 2 500, 3 1000, 4 2000 kHz */
static const uint16_t SPAN[5] = { 100, 200, 500, 1000, 2000 };

#define AW 56                              /* colonne dello spettro audio */
#define SN 41                              /* punti dello scope */
#define WR 11                              /* righe della cascata */
static uint32_t s_work[1568 / 4];          /* memoria FFT (af_bytes(128)) */
static uint8_t s_wf[AW * WR], s_disp[AW], s_peak[AW], s_sc[SN];

/* ---------- tela a fasce ----------
 * Con DV Detect al lavoro la tela ha solo canvas_rows righe: il corpo di TELA viene ripetuto per ogni fascia. */
#ifndef FASCIA_MAX
#define FASCIA_MAX 80
#endif
static int16_t s_b0, s_b1;
static bool apri(int x0, int x1, int y, int y1, uint16_t bg)
{
    int n = FASCIA_MAX; cec_dv_detect_t d;
    if (y >= y1) return false;
    if (dv && dv->h.ver >= 2) { dv->detect(&d); if (d.canvas_rows && d.canvas_rows < n) n = d.canvas_rows; }
    s_b0 = (int16_t)y; s_b1 = (int16_t)(y + n < y1 ? y + n : y1);
    gfx->canvas_open(x0, x1, s_b0, s_b1, bg);
    return true;
}
#define TELA(x0, x1, y0, y1, bg) for (int y_ = (y0); apri(x0, x1, y_, y1, bg); gfx->canvas_flush(), y_ = s_b1)
static void fill(int y, int x, int w, int h, uint16_t c)
{
    if (y < s_b0) { h -= s_b0 - y; y = s_b0; }
    if (y + h > s_b1) h = s_b1 - y;
    if (h > 0 && w > 0) gfx->fill(y, x, w, h, c);
}

/* ---------- utilita' ---------- */
static int tw(const cec_font_t *f, const char *s) { return font->width(f, s); }
static void tl(const cec_font_t *f, int y, int x, const char *s, uint16_t c) { if (y < s_b1 && y + (f == &N38 ? 46 : f == &F20 ? 26 : 20) > s_b0) font->text(f, y, x, s, c, CEC_BG_CANVAS); }
static void tr(const cec_font_t *f, int y, int x, const char *s, uint16_t c) { tl(f, y, x - tw(f, s), s, c); }
static void tc(const cec_font_t *f, int y, int x, const char *s, uint16_t c) { tl(f, y, x - tw(f, s) / 2, s, c); }
static void rr(int y, int x, int w, int h, uint16_t c)         /* rettangolo con gli angoli smussati */
{
    fill(y, x + 2, w - 4, 1, c); fill(y + 1, x + 1, w - 2, 1, c);
    fill(y + 2, x, w, h - 4, c);
    fill(y + h - 2, x + 1, w - 2, 1, c); fill(y + h - 1, x + 2, w - 4, 1, c);
}
static void scheda(int y, int x, int w, int h, uint16_t bordo, uint16_t c) { rr(y, x, w, h, bordo); rr(y + 1, x + 1, w - 2, h - 2, c); }
static void pill(int y, int x, int w, int h, const char *t, uint16_t bg, uint16_t fg) { rr(y, x, w, h, bg); tc(&F11, y + (h - 11) / 2, x + w / 2, t, fg); }

static const char *banda(uint32_t f10)
{
    uint32_t m = f10 / 100000u;
    return m < 14 ? "HF" : m < 19 ? "17M" : m < 23 ? "15M" : m < 26 ? "12M" : m < 28 ? "CB" : m < 40 ? "10M" : m < 60 ? "6M" :
           m < 110 ? "FM" : m < 140 ? "AIR" : m < 200 ? "2M" : m < 300 ? "135CM" : m < 580 ? "70CM" : "33CM";
}
static const char *modo(const cec_vfo_info_t *i)
{
    static const char *const M[5] = { "FM", "AM", "DSB", "CW", "FCW" };
    return i->mod == 2 && i->sb ? (i->sb == 1 ? "USB" : "LSB") : M[i->mod % 5];
}
static void passo(uint32_t st, char *b, int n)                 /* 10 Hz -> "12.5k" */
{
    if (st < 100) { dk_sprintf(b, n, "%lu Hz", (unsigned long)st * 10); return; }
    uint32_t r = st % 100u;
    if (!r) dk_sprintf(b, n, "%luk", (unsigned long)(st / 100u));
    else if (r % 10u) dk_sprintf(b, n, "%lu.%02luk", (unsigned long)(st / 100u), (unsigned long)r);
    else dk_sprintf(b, n, "%lu.%luk", (unsigned long)(st / 100u), (unsigned long)(r / 10u));
}
static void shift(const cec_vfo_info_t *i, char *b, int n)
{
    int32_t d = (int32_t)(i->tx_f10 - i->rx_f10);
    if (!d) { dk_sprintf(b, n, "SIMPLEX"); return; }
    uint32_t a = (uint32_t)(d < 0 ? -d : d), m = a / 100000u, k = a % 100000u / 1000u;
    dk_sprintf(b, n, k % 10u ? "%c%lu.%02lu" : "%c%lu.%lu", d < 0 ? '-' : '+', (unsigned long)m, (unsigned long)(k % 10u ? k : k / 10u));
}

/* ---------- impostazioni della radio cercate per nome ---------- */
static bool figlio(uint8_t *p, int d, const char *nome, cec_cfg_t *c)
{
    for (p[d] = 0; p[d] < 40; p[d]++) {
        if (sys->cfg_info(p, d + 1, c)) return false;
        if (!strcmp(c->name, nome)) return true;
    }
    return false;
}
/* via = "Radio|Dual Watch"; restituisce la profondita', 0 = non trovata */
static int cerca(const char *via, uint8_t *p, cec_cfg_t *c)
{
    char n[24]; int d = 0;
    while (*via && d < 4) {
        int k = 0;
        while (*via && *via != '|') { if (k < 23) n[k++] = *via; via++; }
        n[k] = 0; if (*via) via++;
        if (!figlio(p, d, n, c)) return 0;
        d++;
    }
    return d;
}
static void valore(const char *via, char *b, int n)
{
    uint8_t p[5]; cec_cfg_t c;
    if (!sys || !cerca(via, p, &c)) { dk_sprintf(b, n, "-"); return; }
    dk_sprintf(b, n, "%s", c.label);
}

/* ---------- le tre righe ---------- */
static int dbm(void) { return (int)s_raw / 2 - 160; }
static uint16_t fondo(int v, bool sel) { return s_tx && s_rx == v ? FTX : !s_tx && s_open && s_rx == v ? FRX : sel ? FSEL : FNO; }

static void misura(int v, int y)                               /* barra del segnale, dentro una tela aperta */
{
    bool q = s_rx == v && (s_tx || s_open);
    int n = q ? s_lev * 12 / 10 : 0;
    for (int i = 0; i < 12; i++) {
        int h = i % 3 ? 5 : 8;
        fill(y + 8 - h, 37 + i * 5 + i / 3, 4, h, i < n ? (s_tx ? RGB565(255, 90, 80) : i < 8 ? VERDE : AMBRA) : LIN);
    }
    fill(y + 9, 37, 63, 1, ORO);
    char b[12];
    if (s_tx && q) { tl(&F14, y - 1, 106, "TX", TXT); return; }
    int d = dbm();
    if (!q) dk_sprintf(b, sizeof b, "S0");
    else { int s = d >= -93 ? 9 : (d + 147) / 6; if (s < 0) s = 0; if (d > -88) dk_sprintf(b, sizeof b, "+%d", (d + 93) / 10 * 10); else dk_sprintf(b, sizeof b, "S%d", s); }
    tl(&F11, y + 1, 105, b, q ? VERDE : BIA);
    if (q) { dk_sprintf(b, sizeof b, "%d", d); tl(&F11, y + 1, 123, b, CHI); }
}

static void riga_basso(int v, const cec_vfo_info_t *i, const cec_vfo_ex_t *x)
{
    char b[16]; bool q = s_rx == v && (s_tx || s_open);
    misura(v, RY(v) + 39);
    if (!(s_tx && q)) {
        if (q) tl(&F14, RY(v) + 39, 149, "RX", VERDE);
        else { shift(i, b, sizeof b); tl(&F14, RY(v) + 39, 151, b, CHI); }
    }
    int ty = i->tx_tone_type ? i->tx_tone_type : i->rx_tone_type; uint32_t t = i->tx_tone_type ? x->tx_tone : x->rx_tone;
    if (!ty) dk_sprintf(b, sizeof b, "T off");
    else if (ty == 1) dk_sprintf(b, sizeof b, "%s %lu.%lu", i->tx_tone_type ? "T" : "R", (unsigned long)(t / 10), (unsigned long)(t % 10));
    else dk_sprintf(b, sizeof b, "DCS");
    tr(&F14, RY(v) + 39, 233, b, ty ? ORO : GRI);
}

static void riga(int v)
{
    cec_vfo_info_t i; cec_vfo_ex_t x; cec_main_ex_t m; char b[20];
    skin->vfo(v, &i); skin->vfo_ex(v, &x); skin->main_ex(&m);
    int y = RY(v); bool sel = m.cur_vfo == v, q = s_rx == v && (s_tx || s_open);
    uint16_t bg = fondo(v, sel), ac = q ? (s_tx ? ROSSO : VERDE) : sel ? BLU : BORDO;
    TELA(0, 240, y, y + 61, NERO) {
    scheda(y, 3, 234, 58, ac, bg);
    if (sel || q) { fill(y + 3, 4, 1, 52, ac); fill(y + 3, 235, 1, 52, ac); fill(y + 1, 6, 228, 1, ac); fill(y + 56, 6, 228, 1, ac); }
    rr(y + 5, 8, 24, 24, sel || q ? ac : PILL);
    b[0] = (char)('A' + v); b[1] = 0;
    tc(&F20, y + 7, 20, b, (sel || q) && !(q && s_tx) ? SCURO : BIA);
    if (i.ch_mode) dk_sprintf(b, sizeof b, "CH%u", i.ch + 1); else dk_sprintf(b, sizeof b, "%s", banda(i.rx_f10));
    tc(&F11, y + 40, 20, b, BLU);
    if (sel && m.entry_len) {                                  /* cifre che si stanno scrivendo */
        int k = 0, n = m.entry_len > 7 ? 7 : m.entry_len; bool punto = false;
        for (int j = 0; j < n; j++) { if (m.entry[j] == '.' || m.entry[j] == '*') punto = true; if (k == 3 && !punto) { b[k++] = '.'; punto = true; } b[k++] = m.entry[j] == '*' ? '.' : m.entry[j]; }
        while (k < 7) { if (k == 3 && !punto) { b[k++] = '.'; punto = true; } else b[k++] = '-'; }
        b[k] = 0;
        tl(&N38, y + 2, 36, b, AMBRA);
    } else {
        uint32_t f = s_tx && q ? i.tx_f10 : i.rx_f10;
        dk_sprintf(b, sizeof b, "%lu.%03lu", (unsigned long)(f / 100000u), (unsigned long)(f / 100u % 1000u));
        tl(&N38, y + 2, 36, b, FREQ);
        int w = tw(&N38, b);
        dk_sprintf(b, sizeof b, "%02lu", (unsigned long)(f % 100u));
        tl(&F11, y + 23, 38 + w, b, GRI);
    }
    pill(y + 5, 166, 24, 14, modo(&i), TEAL, BIA);
    fill(y + 5, 193, 20, 14, FIL);         /* disegno del filtro */
    int st = i.mod == 0 && !i.narrow ? 0 : 3;
    for (int k = 0; k < 11; k++) fill(y + 8 + k, 199 + st - k / 3, 9 - 2 * st + 2 * (k / 3), 1, FILB);
    fill(y + 5, 203, 1, 14, AMBRA);
    if (i.mod == 0 || i.mod == 4) dk_sprintf(b, sizeof b, i.narrow ? "12k" : "25k");
    else { valore("Radio|SSB/CW Filter", b, sizeof b); char *k = strchr(b, ' '); if (k) { k[0] = 'k'; k[1] = 0; } }
    tr(&F11, y + 7, 233, b, BLU);
    if (i.ch_mode && i.name[0]) { dk_sprintf(b, 13, "%s", i.name); while (strlen(b) > 1 && tw(&F14, b) > 67) b[strlen(b) - 1] = 0; tr(&F14, y + 21, 233, b, BIA); }
    else { dk_sprintf(b, sizeof b, "SQL %u", x.sql); tl(&F14, y + 21, 164, b, BIA); passo(x.step_f10, b, sizeof b); tr(&F14, y + 21, 233, b, CHI); }
    riga_basso(v, &i, &x);
    }
}

static void solo_misura(int v)
{
    cec_vfo_info_t i; cec_vfo_ex_t x; skin->vfo(v, &i); skin->vfo_ex(v, &x);
    cec_main_ex_t m; skin->main_ex(&m);
    TELA(36, 234, RY(v) + 38, RY(v) + 54, fondo(v, m.cur_vfo == v)) {
    riga_basso(v, &i, &x);
    }
}

/* ---------- spettro dell'audio ---------- */
static uint16_t calore(int v) { return s_pal == 9 && v < 24 ? FCAR : scope->heat(CEC_PAL_CLASSIC, v); }   /* chiaro: niente nero */
static void barre(int y, int h)                                /* dentro una tela: barre + cascata */
{
    int hb = h * 55 / 100, nr = (h - hb - 1) / 2; if (nr > WR) nr = WR;
    for (int i = 0; i < AW; i++) {
        int a = s_disp[i] * (hb - 2) / 255, p = s_peak[i] * (hb - 2) / 255;
        fill(y + hb - a, 8 + i * 4, 3, a, RGB565(70, 200, 140));
        fill(y + hb - p - 1, 8 + i * 4, 3, 1, BIA);
        for (int r = 0; r < nr; r++) fill(y + hb + 1 + r * 2, 8 + i * 4, 4, 2, calore(s_wf[r * AW + i]));
    }
}
static void af_ferma(void) { if (s_af) { scope->af_end(); s_af = 0; } }
static void af_parti(void)
{
    if (s_af || !scope) return;
    memset(s_disp, 0, sizeof s_disp); memset(s_peak, 0, sizeof s_peak); memset(s_wf, 0, sizeof s_wf);
    s_af = scope->af_bytes(128) <= sizeof s_work && scope->af_begin(s_work, sizeof s_work, 128);
    dk_log("abc: af %d", s_af);
}

/* ---------- fascia ---------- */
static const char *digitale(char *chi, char *a)
{
    static const char *const P[5] = { "DIGIT.", "DMR", "D-STAR", "YSF", "P25" };
    cec_dv_detect_t d; chi[0] = a[0] = 0;
    if (!dv || dv->h.ver < 2 || dv->detect(&d) == CEC_DVD_IDLE || d.state == CEC_DVD_LISTEN) return NULL;
    if (d.has_call) {
        if (d.proto == CEC_DV_DMR) { dk_sprintf(chi, 14, "%lu", (unsigned long)d.src); dk_sprintf(a, 14, "%s%lu", d.group ? "TG " : "", (unsigned long)d.dst); }
        else { int k = 0; while (k < 8 && d.from[k] && d.from[k] != '/' && d.from[k] != ' ') { chi[k] = d.from[k]; k++; } chi[k] = 0; dk_sprintf(a, 11, "%s", d.to); }
    }
    return P[d.proto % 5];
}
static void fascia(void)
{
    char chi[16], a[16], b[24]; const char *p = digitale(chi, a);
    TELA(0, 240, FY, TY, NERO) {
    scheda(FY + 1, 3, 234, 28, BORDO, CARTA);
    if (p) { pill(FY + 6, 8, 48, 18, p, BLU, SCURO); tl(&F20, FY + 5, 63, chi, BIA); tr(&F14, FY + 8, 230, a, GRI); }
    else if (s_af && s_pag != P_SCOPE) barre(FY + 2, 26);
    else {
        int acq = dk->version >= 6 ? dk->auto_cq(CEC_ACQ_INFO) : 0;
        cec_gps_info_t gi; bool on = gps && gps->info(&gi);
        if (acq & 0xFF) { dk_sprintf(b, sizeof b, "AUTO CQ  %d", acq >> 8 & 0xFF); tl(&F14, FY + 8, 10, b, AMBRA); }
        else {
            if (!on) dk_sprintf(b, sizeof b, "GPS OFF"); else if (gi.fix_mode < 2) dk_sprintf(b, sizeof b, "GPS..."); else dk_sprintf(b, sizeof b, "GPS %u sat", gi.sats_used);
            tl(&F14, FY + 8, 10, b, on && gi.fix_mode >= 2 ? VERDE : GRI);
        }
        const char *c = gps ? gps->my_call() : "";
        tc(&F20, FY + 5, 124, c && c[0] ? c : "RT-950", BIA);
        char g[5]; if (gps && gps->my_grid(g)) tr(&F14, FY + 8, 230, g, CHI);
    }
    }
}

/* ---------- pagine ---------- */
static const char *const NOMI[8] = { "SQUELCH", "POWER", "MODE", "STEP", "WIDTH", "SHIFT", "DUAL W", "AUTO CQ" };
static void linguette(void)
{
    static const char *const T[3] = { "RADIO", "SCOPE", "INFO" };
    char b[20];
    TELA(0, 240, TY, PY, NERO) {
    for (int i = 0; i < 3; i++) pill(TY + 1, 4 + i * 52, i == 2 ? 40 : 48, 14, T[i], i == s_pag ? BLU : CARTA, i == s_pag ? SCURO : GRI);
    if (s_nota[0]) dk_sprintf(b, sizeof b, "%s", s_nota);
    else if (s_pag == P_RADIO) dk_sprintf(b, sizeof b, "%s", s_sel < 0 ? "</> pick" : "up/down change");
    else if (s_pag == P_SCOPE) dk_sprintf(b, sizeof b, "</> %u kHz", SPAN[s_span]);
    else dk_sprintf(b, sizeof b, "EXIT page");
    tr(&F11, TY + 3, 235, b, s_nota[0] ? AMBRA : GRI);
    }
}
static void riquadri(void)
{
    static const char *const PW[3] = { "HIGH", "MID", "LOW" };
    cec_radio_info_t r; cec_vfo_info_t i; cec_vfo_ex_t x; cec_main_ex_t m; char b[24];
    skin->radio(&r); skin->main_ex(&m); int v = m.cur_vfo % 3; skin->vfo(v, &i); skin->vfo_ex(v, &x);
    TELA(0, 240, PY, 320, NERO) {
    for (int k = 0; k < 8; k++) {
        int px = 3 + k % 4 * 59, py = PY + 1 + k / 4 * 34; uint16_t c = LIN;
        switch (k) {
        case 0: dk_sprintf(b, sizeof b, "%u", x.sql); c = BLU; break;
        case 1: dk_sprintf(b, sizeof b, "%s", PW[i.power % 3]); c = i.power == 0 ? RGB565(240, 60, 60) : i.power == 1 ? AMBRA : VERDE; break;
        case 2: dk_sprintf(b, sizeof b, "%s", modo(&i)); c = TEAL; break;
        case 3: passo(x.step_f10, b, sizeof b); break;
        case 4: if (i.mod == 0 || i.mod == 4) { dk_sprintf(b, sizeof b, "%s", i.narrow ? "NARROW" : "WIDE"); c = BLU; } else { valore("Radio|SSB/CW Filter", b, sizeof b); c = BLU; } break;
        case 5: if (i.tx_f10 == i.rx_f10) dk_sprintf(b, sizeof b, "OFF"); else { shift(&i, b, sizeof b); c = ORO; } break;
        case 6: dk_sprintf(b, sizeof b, "%s", r.dual_watch ? "ON" : "OFF"); if (r.dual_watch) c = VERDE; break;
        default: { bool on = dk->version >= 6 && dk->auto_cq(CEC_ACQ_STATE) > 0; dk_sprintf(b, sizeof b, "%s", on ? "ON" : "OFF"); if (on) c = ROSSO; }
        }
        bool sel = k == s_sel;
        scheda(py, px, 56, 31, sel ? BLU : LIN, sel ? TSEL : CARTA);
        fill(py + 3, px + 6, 44, 2, c);
        tc(&F14, py + 5, px + 28, b, BIA);
        tc(&F11, py + 19, px + 28, NOMI[k], sel ? BLU : GRI);
    }
    }
}
static void scope_avvia(void)
{
    if (!radio || radio->h.ver < 4) return;
    if (s_pag != P_SCOPE) { radio->scope(NULL, NULL); return; }
    cec_vfo_info_t i; cec_main_ex_t m; skin->main_ex(&m); skin->vfo(m.cur_vfo % 3, &i);
    uint32_t sp = SPAN[s_span] * 100u;
    cec_rscope_t c = { .start_f10 = i.rx_f10 - sp / 2, .step_f10 = sp / (SN - 1), .npts = SN, .settle_us = 2000, .burst = 3 };
    memset(s_sc, 0, sizeof s_sc); if (!s_af) memset(s_wf, 0, sizeof s_wf);
    int e = radio->scope(&c, s_sc); s_scseq = 0;
    dk_log("abc: scope %d", e);
}
static void pag_scope(void)
{
    TELA(0, 240, PY, 320, NERO) {
    scheda(PY + 1, 3, 234, 67, BORDO, FCAR);
    if (s_af) { barre(PY + 4, 60); continue; }
    int lo = 255; for (int i = 0; i < SN; i++) if (s_sc[i] && s_sc[i] < lo) lo = s_sc[i];
    for (int i = 0; i < SN; i++) {
        int a = s_sc[i] ? s_sc[i] - lo : 0, h = 2 + a * 26 / 100; if (h > 28) h = 28;
        int px = 8 + i * 11 / 2;
        fill(PY + 33 - h, px, 5, h, a > 60 ? AMBRA : a > 24 ? RGB565(70, 200, 140) : RGB565(50, 110, 150));
        for (int r = 0; r < WR; r++) fill(PY + 44 + r * 2, px, 6, 2, calore(s_wf[r * AW + i]));
    }
    fill(PY + 4, 120, 1, 29, AMBRA);
    cec_vfo_info_t vi; cec_main_ex_t m; char b[12]; skin->main_ex(&m); skin->vfo(m.cur_vfo % 3, &vi);
    uint32_t sp = SPAN[s_span] * 50u, f;
    for (int k = 0; k < 3; k++) {
        f = vi.rx_f10 + (uint32_t)(k - 1) * sp;
        dk_sprintf(b, sizeof b, "%lu.%03lu", (unsigned long)(f / 100000u), (unsigned long)(f / 100u % 1000u));
        if (k == 0) tl(&F11, PY + 33, 8, b, GRI); else if (k == 1) tc(&F11, PY + 33, 120, b, AMBRA); else tr(&F11, PY + 33, 232, b, GRI);
    }
    }
}
static void pag_info(void)
{
    static const char *const S[4][2] = { { "PF1", "Keys|PF1" }, { "PF2", "Keys|PF2" }, { "< long", "Keys|LEFT Long" }, { "> long", "Keys|RIGHT Long" } };
    static const char *const D[4][2] = { { "CQ file", "Radio|Auto CQ|Auto CQ" }, { "CQ wait", "Radio|Auto CQ|Auto CQ Wait" }, { "CW speed", "CW & Digital|CW|CW Speed" }, { "CW key", "CW & Digital|CW|Morse Key Type" } };
    char b[24];
    TELA(0, 240, PY, 320, NERO) {
    scheda(PY + 1, 3, 234, 67, BORDO, FCAR);
    fill(PY + 6, 120, 1, 57, LIN);
    for (int k = 0; k < 4; k++) {
        int y = PY + 5 + k * 15;
        tl(&F11, y + 1, 9, S[k][0], GRI); valore(S[k][1], b, sizeof b);
        while (strlen(b) > 1 && tw(&F14, b) > 70) b[strlen(b) - 1] = 0;
        tr(&F14, y - 1, 115, b, BIA);
        tl(&F11, y + 1, 126, D[k][0], GRI); valore(D[k][1], b, sizeof b);
        while (strlen(b) > 1 && tw(&F14, b) > 58) b[strlen(b) - 1] = 0;
        tr(&F14, y - 1, 231, b, BIA);
    }
    }
}
static void pagina(void) { if (s_pag == P_RADIO) riquadri(); else if (s_pag == P_SCOPE) pag_scope(); else pag_info(); }

/* ---------- stato della radio ---------- */
static void stato(void)
{
    cec_radio_info_t r; skin->radio(&r); cec_main_ex_t m; skin->main_ex(&m);
    bool op = !r.tx && r.sq_open;
    uint8_t rx = r.tx ? r.tx_vfo : op ? r.rx_vfo : 9;          /* in silenzio il doppio ascolto salta di continuo: non e' una riga che riceve */
    if (rx != s_rx || r.tx != s_tx || op != s_open) {
        if (s_rx < 3) s_dirty |= D_R0 << s_rx;
        if (rx < 3) s_dirty |= D_R0 << rx;
        if (op != s_open || r.tx != s_tx) { s_dirty |= D_FAS; if (s_pag == P_SCOPE) s_dirty |= D_PAG; dk_log("abc: %s %c", r.tx ? "TX" : op ? "RX" : "fine", rx < 3 ? 'A' + rx : '-'); }
        s_rx = rx; s_tx = r.tx; s_open = op;
        if (op) af_parti(); else af_ferma();
    }
    if (m.cur_vfo != s_cur) {
        if (s_cur < 3) s_dirty |= D_R0 << s_cur;
        s_cur = m.cur_vfo; if (s_cur < 3) s_dirty |= D_R0 << s_cur;
        s_dirty |= D_PAG; scope_avvia();
    }
    if ((r.s_level != s_lev || r.rssi_raw != s_raw) && (s_open || s_tx)) { s_lev = r.s_level; s_raw = r.rssi_raw; if (s_rx < 3) s_met |= 1 << s_rx; }
}

static bool mia(void) { cec_radio_info_t r; skin->radio(&r); return skin->screen() == CEC_SCR_MAIN && r.ui_mode == FACE_UI_MAIN; }

static void pezzo(uint8_t d)
{
    if (d < D_FAS) riga(d == 1 ? 0 : d == 2 ? 1 : 2);
    else if (d == D_FAS) fascia();
    else if (d == D_TAB) linguette();
    else if (d == D_PAG) pagina();
    else if (d == D_STA) gfx->std_status_bar(false);
}

static void preferenze(void)                                   /* Setup > Skin & Layout */
{
    colori();
    static uint8_t gia; int a = dk->cfg_find("first_tab"), b = dk->cfg_find("span");
    if (!gia && a >= 0) s_pag = (uint8_t)(dk->cfg_get(a) % 3);
    static int8_t ult = -1; int v = b >= 0 ? dk->cfg_get(b) % 5 : 2;
    if (v != ult) { ult = (int8_t)v; s_span = (uint8_t)v; }
    gia = 1;
}

static void draw(const cec_face_ev_t *e)
{
    if (e->screen != CEC_SCR_MAIN || (e->ui_mode != FACE_UI_MAIN && e->ui_mode != FACE_UI_SCAN)) { skin->classic(e); return; }
    switch (e->part) {
    case FACE_ALL: case FACE_PANELS: case FACE_REPEAT:
        preferenze(); stato(); s_dirty = 0;
        for (uint8_t d = 64; d; d >>= 1) pezzo(d);
        scope_avvia();
        break;
    case FACE_STATUS: case FACE_BATTERY: case FACE_LOCK: s_dirty |= D_STA; break;
    case FACE_VFO: case FACE_PANEL: case FACE_FLAGS:
        if (e->vfo < 3) s_dirty |= D_R0 << e->vfo;
        s_dirty |= D_PAG; if (e->vfo == s_cur) scope_avvia();
        break;
    case FACE_METER: if (e->kind == 1) { s_lev = e->level > 10 ? 10 : (uint8_t)e->level; if (e->vfo < 3) s_met |= 1 << e->vfo; } break;
    default: break;
    }
}

static void tick(void)
{
    if (!mia()) { af_ferma(); s_open = false; s_rx = 9; return; }
    uint32_t t = dk->millis();
    stato();
    if (s_sel >= 0 && t - s_selt > 6000u) { s_sel = -1; s_dirty |= D_TAB | D_PAG; }
    if (s_nota[0] && t - s_notat > 2000u) { s_nota[0] = 0; s_dirty |= D_TAB; }
    if (dv && dv->h.ver >= 2) { cec_dv_detect_t d; dv->detect(&d); if (d.seq != s_dvseq) { s_dvseq = d.seq; s_dirty |= D_FAS; } }
    if (s_af && t - s_tf >= 60u) {
        uint8_t c[AW]; int l;
        if (scope->af_frame(c, AW, 3400, &l)) {
            s_tf = t; scope->smooth(s_disp, s_peak, c, AW, 24, 4);
            memmove(s_wf + AW, s_wf, AW * (WR - 1)); memcpy(s_wf, c, AW);
            s_dirty |= s_pag == P_SCOPE ? D_PAG : D_FAS;
        }
    } else if (!s_af && s_pag == P_SCOPE && radio && radio->h.ver >= 4) {
        uint32_t q = radio->scope_seq();
        if (q >> 8 != s_scseq >> 8 && t - s_tf >= 200u) {
            s_tf = t; s_scseq = q; int lo = 255;
            for (int i = 0; i < SN; i++) if (s_sc[i] && s_sc[i] < lo) lo = s_sc[i];
            memmove(s_wf + AW, s_wf, AW * (WR - 1));
            for (int i = 0; i < SN; i++) { int a = s_sc[i] ? (s_sc[i] - lo) * 3 : 0; s_wf[i] = (uint8_t)(a > 255 ? 255 : a); }
            s_dirty |= D_PAG;
        }
    }
    if (t - s_ts >= 5000u) { s_ts = t; s_dirty |= D_STA; if (!s_af) s_dirty |= D_FAS; }
    if (s_dirty) { static uint8_t giro;                                     /* a turno, cosi' nessun pezzo resta indietro */
        do giro = (uint8_t)((giro + 1) & 7); while (!(s_dirty >> giro & 1));
        uint8_t d = (uint8_t)(1u << giro); s_dirty &= ~d; if (d < D_FAS) s_met &= ~d; pezzo(d); }
    else if (s_met && t - s_tm >= 100u) { s_tm = t; int v = s_met & 1 ? 0 : s_met & 2 ? 1 : 2; s_met &= ~(1 << v); solo_misura(v); }
}

/* ---------- tasti ---------- */
static void nota(const char *s) { dk_sprintf(s_nota, sizeof s_nota, "%s", s); s_notat = dk->millis(); s_dirty |= D_TAB; }
static void opzione(const char *via, int d)
{
    uint8_t p[5]; cec_cfg_t c; int n = cerca(via, p, &c);
    if (!n || !c.n) { nota("not found"); return; }
    if (sys->cfg_set(p, n, (c.cur + c.n + d) % c.n)) nota("not possible");
}
static void cambia(int d)                                      /* d = +1 su, -1 giu */
{
    cec_main_ex_t m; skin->main_ex(&m); int v = m.cur_vfo % 3; cec_vfo_cfg_t c; uint32_t k = 0;
    if (!radio || radio->vfo_get(v, &c)) return;
    switch (s_sel) {
    case 0: if ((d > 0 && c.sql >= 9) || (d < 0 && !c.sql)) return; c.sql = (uint8_t)(c.sql + d); k = CEC_VF_SQL; break;
    case 1: if ((d > 0 && !c.power) || (d < 0 && c.power >= 2)) return; c.power = (uint8_t)(c.power - d); k = CEC_VF_POWER; break;
    case 2: c.mod = (uint8_t)((c.mod + 5 + d) % 5); k = CEC_VF_MOD; break;
    case 3: c.step = (uint8_t)((c.step + 15 + d) % 15); k = CEC_VF_STEP; break;
    case 4: if (c.mod == 0 || c.mod == 4) { c.narrow ^= 1; k = CEC_VF_NARROW; } else opzione("Radio|SSB/CW Filter", d); break;
    case 5:
        c.dir = (uint8_t)((c.dir + 3 + d) % 3); k = CEC_VF_DIR;
        if (c.dir && !c.offset_f10) { c.offset_f10 = c.rx_f10 < 30000000u ? 60000u : 500000u; k |= CEC_VF_OFFSET; }
        break;
    case 6: opzione("Radio|Dual Watch", 1); break;
    case 7: { int e = dk->version >= 6 ? dk->auto_cq(dk->auto_cq(CEC_ACQ_STATE) > 0 ? CEC_ACQ_STOP : CEC_ACQ_START) : -1; if (e == -1) nota("no sound file"); else if (e < 0) nota("not possible"); } break;
    }
    if (k) { int e = radio->vfo_set(v, &c, k); dk_log("abc: set %d k%lx = %d", s_sel, (unsigned long)k, e); if (e) nota(e == -2 && c.ch_mode ? "channel" : "not possible"); }
    s_dirty |= D_R0 << v | D_PAG | D_FAS;
    if (s_sel == 0) s_dirty |= 7;
}
static bool key(uint8_t k, uint8_t ev)
{
    if (!mia()) return false;
    cec_main_ex_t m; skin->main_ex(&m);
    if (m.entry_len || !(ev & (EV_PRESS | EV_REPEAT))) return false;   /* le cifre e le pressioni lunghe restano della radio */
    if (k == K_EXIT && ev == EV_PRESS) {
        if (s_sel >= 0) s_sel = -1; else { s_pag = (uint8_t)((s_pag + 1) % 3); scope_avvia(); }
        s_dirty |= D_TAB | D_PAG | D_FAS; return true;
    }
    if (k == K_LEFT || k == K_RIGHT) {
        if (ev != EV_PRESS) return false;
        int d = k == K_RIGHT ? 1 : -1;
        if (s_pag == P_RADIO) { s_sel = (int8_t)(s_sel < 0 ? 0 : (s_sel + 8 + d) % 8); s_selt = dk->millis(); }
        else if (s_pag == P_SCOPE) { if ((d > 0 && s_span < 4) || (d < 0 && s_span)) s_span = (uint8_t)(s_span + d); scope_avvia(); }
        s_dirty |= D_TAB | D_PAG; return true;
    }
    if ((k == K_UP || k == K_DOWN) && s_pag == P_RADIO && s_sel >= 0) { s_selt = dk->millis(); cambia(k == K_UP ? 1 : -1); s_dirty |= D_TAB; return true; }
    return false;
}
static void fine(void) { af_ferma(); if (radio && radio->h.ver >= 4) radio->scope(NULL, NULL); }

static const cec_skin_cb_t CB = { .draw = draw, .tick = tick, .exit = fine, .key = key,
    .screens = 1ull << CEC_SCR_MAIN | CEC_SKIN_HAS_KEY | CEC_SKIN_MAIN_PTT | CEC_SKIN_DRAWS_ENTRY };

const void *dock_main(int entry)
{
    (void)entry; dk_modules();
    bool ok = font->h.ver >= 2 && font->open_std(&F11, CEC_FONT_S11) && font->open_std(&F14, CEC_FONT_S14) &&
              font->open_std(&F20, CEC_FONT_S20) && font->open_asset(&N38, ASSET_N38_OFF);
    dk_log("triflash: caratteri %d", ok);
    return &CB;
}

/*
 * ================================================================
 *  CHARA EDITION v1.0  -  Minecraft PS3 (BLES01976)
 * ================================================================
 *  Version inicial. Nunca probada en PS3 real con anterioridad.
 *  - Menu con paginas (Combate / Aim / Vida / Mover / Extra)
 *  - Aimbot, kill aura, reach, god mode, speed, anti-kb
 *  - Persistencia en addresses.txt y settings.txt
 *  - Hook en cellGcmSetFlip para dibujo y HUD
 *
 *  IMPORTANTE: no probado en PS3 real.
 * ================================================================
 */

#include <sys/prx.h>
#include <sys/moduleexport.h>
#include <sys/return_code.h>
#include <sys/ppu_thread.h>
#include <sys/timer.h>
#include <cell/pad.h>
#include <cell/dbgfont.h>
#include <cell/gcm.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#include "addresses.h"
#include "menu.h"

static Cfg g_cfg;

#define DEG2RAD  0.017453292f
#define RAD2DEG  57.29578f

/* ================================================================
 *  1. MODULO SPRX
 * ================================================================ */
extern "C" int chara_start(size_t args, void* argp);
extern "C" int chara_stop(size_t args, void* argp);

SYS_MODULE_INFO(CharaEdition, 0, 1, 0);
SYS_MODULE_START(chara_start);
SYS_MODULE_STOP(chara_stop);

/* ================================================================
 *  ACCESO A MEMORIA
 * ================================================================ */
#ifdef CHARA_HOST_TEST
extern uint32_t host_mem_rd32(uint32_t addr);
extern void     host_mem_wr32(uint32_t addr, uint32_t val);
#define RAW_RD32(a)     host_mem_rd32(a)
#define RAW_WR32(a, v)  host_mem_wr32((a), (v))
#else
#define RAW_RD32(a)     (*(volatile uint32_t*)(a))
#define RAW_WR32(a, v)  (*(volatile uint32_t*)(a) = (v))
#endif

static bool addr_ok(uint32_t a)
{
    return ((a & 3u) == 0u) && (a >= MEM_MIN) && (a < MEM_MAX);
}

static bool num_ok(double v)
{
    return (v == v) && (v > -1.0e8) && (v < 1.0e8);
}

static bool rd_u32(uint32_t a, uint32_t* out)
{
    if (!addr_ok(a)) return false;
    *out = RAW_RD32(a);
    return true;
}

static bool wr_u32(uint32_t a, uint32_t v)
{
    if (!addr_ok(a)) return false;
    RAW_WR32(a, v);
    return true;
}

static bool rd_f32(uint32_t a, float* out)
{
    uint32_t u;
    float f;
    if (!rd_u32(a, &u)) return false;
    memcpy(&f, &u, sizeof(f));
    if (!num_ok(f)) return false;
    *out = f;
    return true;
}

static bool wr_f32(uint32_t a, float v)
{
    uint32_t u;
    if (!num_ok(v)) return false;
    memcpy(&u, &v, sizeof(u));
    return wr_u32(a, u);
}

static bool rd_f64(uint32_t a, float* out)
{
    uint32_t hi, lo;
    uint64_t bits;
    double d;
    if (!rd_u32(a, &hi) || !rd_u32(a + 4u, &lo)) return false;
    bits = ((uint64_t)hi << 32) | (uint64_t)lo;
    memcpy(&d, &bits, sizeof(d));
    if (!num_ok(d)) return false;
    *out = (float)d;
    return true;
}

static bool wr_f64(uint32_t a, float v)
{
    double d = (double)v;
    uint64_t bits;
    if (!num_ok(d)) return false;
    if (!addr_ok(a) || !addr_ok(a + 4u)) return false;
    memcpy(&bits, &d, sizeof(bits));
    return wr_u32(a, (uint32_t)(bits >> 32)) &&
           wr_u32(a + 4u, (uint32_t)(bits & 0xFFFFFFFFu));
}

static bool rd_coord(uint32_t a, float* o) { return COORD_IS_DOUBLE ? rd_f64(a, o) : rd_f32(a, o); }
static bool wr_coord(uint32_t a, float v)  { return COORD_IS_DOUBLE ? wr_f64(a, v) : wr_f32(a, v); }
static bool rd_reach(uint32_t a, float* o) { return REACH_IS_DOUBLE ? rd_f64(a, o) : rd_f32(a, o); }
static bool wr_reach(uint32_t a, float v)  { return REACH_IS_DOUBLE ? wr_f64(a, v) : wr_f32(a, v); }

/* Valida salud antes de devolver el puntero del jugador.
 * Evita escribir en direcciones basura si el puntero esta corrupto. */
static bool get_player(uint32_t* base)
{
    uint32_t p;
    float hp;

    if (!HAVE_PLAYER) return false;
    if (!rd_u32(ADDR_PLAYER_PTR, &p)) return false;
    if (!addr_ok(p)) return false;

    if (OFF_HEALTH != OFF_NONE) {
        if (!rd_f32(p + OFF_HEALTH, &hp)) return false;
        if (hp < 0.0f || hp > 40.0f) return false;
    }

    *base = p;
    return true;
}

/* ================================================================
 *  2. LISTA DE OPCIONES DEL MENU
 * ================================================================ */
static Opcion g_ops[OP_COUNT] = {
    /* ---- COMBATE ---- */
    { "Reach Fix",          TIPO_TOGGLE, PAG_COMBATE, false, false, 0.0f,  0.0f,   0.0f, 0.0f, 0, ""    },
    { "Distancia",          TIPO_SLIDER, PAG_COMBATE, false, false, 5.0f,  4.5f,  20.0f, 0.5f, 1, ""    },
    { "Kill Aura",          TIPO_TOGGLE, PAG_COMBATE, false, false, 0.0f,  0.0f,   0.0f, 0.0f, 0, ""    },
    { "Golpes por seg",     TIPO_SLIDER, PAG_COMBATE, false, false, 3.0f,  1.0f,  10.0f, 1.0f, 0, "/s"  },
    { "Incluir jugadores",  TIPO_TOGGLE, PAG_COMBATE, false, false, 0.0f,  0.0f,   0.0f, 0.0f, 0, ""    },
    /* ---- AIM ---- */
    { "Auto-Aim",           TIPO_TOGGLE, PAG_AIM,     false, false, 0.0f,  0.0f,   0.0f, 0.0f, 0, ""    },
    { "Fuerza",             TIPO_SLIDER, PAG_AIM,     false, false, 50.0f, 5.0f, 100.0f, 5.0f, 0, "%"   },
    { "Campo (FOV)",        TIPO_SLIDER, PAG_AIM,     false, false, 45.0f, 10.0f, 60.0f, 5.0f, 0, "deg" },
    { "Solo al atacar R1",  TIPO_TOGGLE, PAG_AIM,     false, true,  0.0f,  0.0f,   0.0f, 0.0f, 0, ""    },
    { "Fijar objetivo",     TIPO_TOGGLE, PAG_AIM,     false, false, 0.0f,  0.0f,   0.0f, 0.0f, 0, ""    },
    { "Mantener",           TIPO_SLIDER, PAG_AIM,     false, false, 0.5f,  0.0f,   3.0f, 0.1f, 1, "s"   },
    { "Indicador pantalla", TIPO_TOGGLE, PAG_AIM,     false, true,  0.0f,  0.0f,   0.0f, 0.0f, 0, ""    },
    /* ---- VIDA ---- */
    { "God Mode",           TIPO_TOGGLE, PAG_VIDA,    false, false, 0.0f,  0.0f,   0.0f, 0.0f, 0, ""    },
    { "Comida infinita",    TIPO_TOGGLE, PAG_VIDA,    false, false, 0.0f,  0.0f,   0.0f, 0.0f, 0, ""    },
    { "Sin dano de caida",  TIPO_TOGGLE, PAG_VIDA,    false, false, 0.0f,  0.0f,   0.0f, 0.0f, 0, ""    },
    /* ---- MOVER ---- */
    { "Speed Hack",         TIPO_TOGGLE, PAG_MOVER,   false, false, 0.0f,  0.0f,   0.0f, 0.0f, 0, ""    },
    { "Velocidad",          TIPO_SLIDER, PAG_MOVER,   false, false, 2.0f,  1.1f,   5.0f, 0.1f, 1, "x"   },
    { "Anti-Knockback",     TIPO_TOGGLE, PAG_MOVER,   false, false, 0.0f,  0.0f,   0.0f, 0.0f, 0, ""    },
    /* ---- EXTRA ---- */
    { "Tema",               TIPO_CHOICE, PAG_EXTRA,   true,  false, 0.0f,  0.0f,   3.0f, 1.0f, 0, ""    },
    { "Recargar addresses", TIPO_ACTION, PAG_EXTRA,   true,  false, 0.0f,  0.0f,   0.0f, 0.0f, 0, ""    }
};

static const char* const PAG_NAMES[PAG_COUNT] = { "COMBATE", "AIM", "VIDA", "MOVER", "EXTRA" };

static MenuState g_menu = { false, PAG_COMBATE, OP_REACH };

static void cfg_reload(void);
static void settings_save_if_dirty(void);

static void apply_theme(int i)
{
    if (i < 0 || i >= THEME_COUNT) i = 0;
    g_pal = THEMES[i];
}

static void init_ops(void)
{
    g_ops[OP_THEME].disponible      = true;
    g_ops[OP_RELOAD].disponible     = true;
    g_ops[OP_REACH].disponible      = HAVE_REACH;
    g_ops[OP_REACH_DIST].disponible = HAVE_REACH;
    g_ops[OP_KILL].disponible       = HAVE_KILL;
    g_ops[OP_KILL_HPS].disponible   = HAVE_KILL;
    g_ops[OP_PLAYERS].disponible    = HAVE_ENTITIES;
    g_ops[OP_AIM].disponible        = HAVE_AIM;
    g_ops[OP_AIM_STR].disponible    = HAVE_AIM;
    g_ops[OP_AIM_FOV].disponible    = HAVE_AIM;
    g_ops[OP_AIM_ATK].disponible    = HAVE_AIM;
    g_ops[OP_AIM_LOCK].disponible   = HAVE_AIM;
    g_ops[OP_AIM_HOLD].disponible   = HAVE_AIM;
    g_ops[OP_AIM_HUD].disponible    = HAVE_AIM;
    g_ops[OP_GOD].disponible        = HAVE_GOD;
    g_ops[OP_FOOD].disponible       = HAVE_FOOD;
    g_ops[OP_NOFALL].disponible     = HAVE_NOFALL;
    g_ops[OP_SPEED].disponible      = HAVE_SPEED;
    g_ops[OP_SPEED_MUL].disponible  = HAVE_SPEED;
    g_ops[OP_ANTIKB].disponible     = HAVE_ANTIKB;
}

static uint32_t g_lock_base = 0;
static uint32_t g_lock_id = 0;
static int      g_lock_idle = 0;
static int      g_lock_lost = 0;
static bool     g_switch_req = false;

static char     g_toast[40] = "";
static uint32_t g_toast_col = 0;
static int      g_toast_frames = 0;

static void toast(const char* text, uint32_t col)
{
    snprintf(g_toast, sizeof(g_toast), "%s", text);
    g_toast_col = col;
    g_toast_frames = TOAST_FRAMES;
}

/* ================================================================
 *  CONFIGURACION (addresses.txt) Y AJUSTES (settings.txt)
 * ================================================================ */
static char g_filebuf[16384];

#ifdef CHARA_HOST_TEST
extern int host_fs_read(const char* path, char* buf, int cap);
extern int host_fs_write(const char* path, const char* buf, int len);
static int fs_read(const char* p, char* b, int c)        { return host_fs_read(p, b, c); }
static int fs_write(const char* p, const char* b, int l) { return host_fs_write(p, b, l); }
#else
#include <cell/fs/cell_fs_file_api.h>

static int fs_read(const char* path, char* buf, int cap)
{
    int fd = -1;
    uint64_t nread = 0;
    int ret;

    ret = cellFsOpen(path, CELL_FS_O_RDONLY, &fd, NULL, 0);
    if (ret != CELL_OK || fd < 0) return -1;

    ret = cellFsRead(fd, buf, (uint64_t)cap, &nread);
    cellFsClose(fd);
    if (ret != CELL_OK) return -1;
    return (int)nread;
}

static int fs_write(const char* path, const char* buf, int len)
{
    int fd = -1;
    uint64_t nwritten = 0;
    int ret;

    ret = cellFsOpen(path, CELL_FS_O_WRONLY | CELL_FS_O_CREAT | CELL_FS_O_TRUNC,
                     &fd, NULL, 0);
    if (ret != CELL_OK || fd < 0) return -1;

    ret = cellFsWrite(fd, buf, (uint64_t)len, &nwritten);
    cellFsClose(fd);
    if (ret != CELL_OK) return -1;
    return (nwritten == (uint64_t)len) ? 0 : -1;
}
#endif

/* --- LOG DE ARRANQUE ---
 * Escribe una marca simple en /dev_hdd0/tmp/CharaEdition_boot.txt
 * desde chara_start(), antes de crear el hilo. Sirve para confirmar
 * que el SPRX realmente llega a ejecutarse en la PS3. */
static void boot_log(void)
{
    fs_write("/dev_hdd0/tmp/CharaEdition_boot.txt", "boot ok\n", 8);
}

static void cfg_defaults(Cfg* c)
{
    memset(c, 0, sizeof(*c));
    c->coord_is_double = 1;
    c->off_pos_x = c->off_pos_y = c->off_pos_z = OFF_NONE;
    c->off_yaw = c->off_pitch = OFF_NONE;
    c->off_health = c->off_food = c->off_saturation = c->off_fall_dist = OFF_NONE;
    c->off_speed = c->off_vel_x = c->off_vel_z = OFF_NONE;
    c->off_ent_x = c->off_ent_y = c->off_ent_z = OFF_NONE;
    c->off_ent_health = c->off_ent_type = c->off_ent_id = OFF_NONE;
    c->entity_ptr_stride = 8;
    c->max_entities = 128;
    c->ent_type_player = ENT_TYPE_NONE;
    c->mem_min = 0x00010000u;
    c->mem_max = 0xC0000000u;
}

static char* trim_str(char* s)
{
    char* e;
    while (*s && (unsigned char)*s <= ' ') s++;
    e = s + strlen(s);
    while (e > s && (unsigned char)e[-1] <= ' ') e--;
    *e = '\0';
    return s;
}

static void lower_str(char* s)
{
    for (; *s; s++) if (*s >= 'A' && *s <= 'Z') *s = (char)(*s - 'A' + 'a');
}

static bool parse_num(const char* s, int64_t* out)
{
    bool neg = false;
    uint64_t v = 0;
    int base = 10, digits = 0;
    if (*s == '-') { neg = true; s++; } else if (*s == '+') s++;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { base = 16; s += 2; }
    for (; *s; s++) {
        int d;
        if (*s >= '0' && *s <= '9') d = *s - '0';
        else if (base == 16 && *s >= 'a' && *s <= 'f') d = *s - 'a' + 10;
        else if (base == 16 && *s >= 'A' && *s <= 'F') d = *s - 'A' + 10;
        else return false;
        v = v * (uint64_t)base + (uint64_t)d;
        digits++;
        if (v > 0xFFFFFFFFu) return false;
    }
    if (digits == 0) return false;
    *out = neg ? -(int64_t)v : (int64_t)v;
    return true;
}

static bool parse_dec(const char* s, double* out)
{
    bool neg = false;
    double v = 0.0, f = 0.1;
    int digits = 0;
    if (*s == '-') { neg = true; s++; } else if (*s == '+') s++;
    for (; *s >= '0' && *s <= '9'; s++) {
        v = v * 10.0 + (double)(*s - '0');
        digits++;
        if (v > 1.0e9) return false;
    }
    if (*s == '.') {
        for (s++; *s >= '0' && *s <= '9'; s++) { v += (double)(*s - '0') * f; f *= 0.1; digits++; }
    }
    if (*s != '\0' || digits == 0) return false;
    *out = neg ? -v : v;
    return true;
}

static void parse_lines(const char* text, int len, bool (*fn)(const char*, const char*),
                        int* ok, int* bad)
{
    char line[160];
    int i = 0;
    if (len >= 3 && (unsigned char)text[0] == 0xEF && (unsigned char)text[1] == 0xBB &&
        (unsigned char)text[2] == 0xBF) i = 3;
    while (i < len) {
        int n = 0;
        bool too_long = false, had_comment = false;
        char *p, *eq, *key, *val;
        while (i < len && text[i] != '\n') {
            if (n < (int)sizeof(line) - 1) line[n++] = text[i]; else too_long = true;
            i++;
        }
        i++;
        line[n] = '\0';
        for (p = line; *p; p++) {
            if (*p == '#' || *p == ';' || (p[0] == '/' && p[1] == '/')) { *p = '\0'; had_comment = true; break; }
        }
        p = trim_str(line);
        if (*p == '\0') continue;
        if (too_long && !had_comment) { (*bad)++; continue; }
        eq = strchr(p, '=');
        if (!eq) { (*bad)++; continue; }
        *eq = '\0';
        key = trim_str(p);
        val = trim_str(eq + 1);
        lower_str(key);
        if (*key == '\0' || *val == '\0') { (*bad)++; continue; }
        if (fn(key, val)) (*ok)++; else (*bad)++;
    }
}

enum { K_BOOL, K_ADDR, K_OFF, K_INT, K_SINT };
typedef struct { const char* key; void* ptr; int kind; int lo; int hi; } CfgKey;

static const CfgKey CFG_KEYS[] = {
    { "coord_is_double",      &g_cfg.coord_is_double,      K_BOOL, 0, 1 },
    { "reach_is_double",      &g_cfg.reach_is_double,      K_BOOL, 0, 1 },
    { "food_is_float",        &g_cfg.food_is_float,        K_BOOL, 0, 1 },
    { "addr_player_ptr",      &g_cfg.addr_player_ptr,      K_ADDR, 0, 0 },
    { "addr_entity_list_ptr", &g_cfg.addr_entity_list_ptr, K_ADDR, 0, 0 },
    { "addr_entity_count",    &g_cfg.addr_entity_count,    K_ADDR, 0, 0 },
    { "addr_entity_end",      &g_cfg.addr_entity_end,      K_ADDR, 0, 0 },
    { "addr_reach",           &g_cfg.addr_reach,           K_ADDR, 0, 0 },
    { "off_pos_x",            &g_cfg.off_pos_x,            K_OFF,  0, 0 },
    { "off_pos_y",            &g_cfg.off_pos_y,            K_OFF,  0, 0 },
    { "off_pos_z",            &g_cfg.off_pos_z,            K_OFF,  0, 0 },
    { "off_yaw",              &g_cfg.off_yaw,              K_OFF,  0, 0 },
    { "off_pitch",            &g_cfg.off_pitch,            K_OFF,  0, 0 },
    { "off_health",           &g_cfg.off_health,           K_OFF,  0, 0 },
    { "off_food",             &g_cfg.off_food,             K_OFF,  0, 0 },
    { "off_saturation",       &g_cfg.off_saturation,       K_OFF,  0, 0 },
    { "off_fall_dist",        &g_cfg.off_fall_dist,        K_OFF,  0, 0 },
    { "off_speed",            &g_cfg.off_speed,            K_OFF,  0, 0 },
    { "off_vel_x",            &g_cfg.off_vel_x,            K_OFF,  0, 0 },
    { "off_vel_z",            &g_cfg.off_vel_z,            K_OFF,  0, 0 },
    { "entity_ptr_stride",    &g_cfg.entity_ptr_stride,    K_INT,  4, 64 },
    { "max_entities",         &g_cfg.max_entities,         K_INT,  1, 512 },
    { "off_ent_x",            &g_cfg.off_ent_x,            K_OFF,  0, 0 },
    { "off_ent_y",            &g_cfg.off_ent_y,            K_OFF,  0, 0 },
    { "off_ent_z",            &g_cfg.off_ent_z,            K_OFF,  0, 0 },
    { "off_ent_health",       &g_cfg.off_ent_health,       K_OFF,  0, 0 },
    { "off_ent_type",         &g_cfg.off_ent_type,         K_OFF,  0, 0 },
    { "off_ent_id",           &g_cfg.off_ent_id,           K_OFF,  0, 0 },
    { "ent_type_player",      &g_cfg.ent_type_player,      K_SINT, -1, 65535 },
    { "mem_min",              &g_cfg.mem_min,              K_ADDR, 0, 0 },
    { "mem_max",              &g_cfg.mem_max,              K_ADDR, 0, 0 }
};

static bool cfg_apply_line(const char* key, const char* val)
{
    int64_t v;
    size_t i;
    if (!parse_num(val, &v)) return false;
    for (i = 0; i < sizeof(CFG_KEYS) / sizeof(CFG_KEYS[0]); i++) {
        const CfgKey* k = &CFG_KEYS[i];
        if (strcmp(k->key, key) != 0) continue;
        switch (k->kind) {
        case K_BOOL:
            if (v != 0 && v != 1) return false;
            *(int*)k->ptr = (int)v;
            return true;
        case K_ADDR:
            if (v < 0 || v > (int64_t)0xFFFFFFFFu || (v & 3) != 0) return false;
            *(uint32_t*)k->ptr = (uint32_t)v;
            return true;
        case K_OFF:
            if (v < 0 || v > (int64_t)OFF_NONE) return false;
            if (v != (int64_t)OFF_NONE && (v & 3) != 0) return false;
            *(uint32_t*)k->ptr = (uint32_t)v;
            return true;
        case K_INT:
            if (v < k->lo || v > k->hi) return false;
            *(int*)k->ptr = (int)v;
            return true;
        case K_SINT:
            if (v < k->lo || v > k->hi) return false;
            *(int32_t*)k->ptr = (int32_t)v;
            return true;
        default:
            return false;
        }
    }
    return false;
}

static void cfg_parse(const char* text, int len)
{
    int ok = 0, bad = 0;
    parse_lines(text, len, cfg_apply_line, &ok, &bad);
    g_cfg.keys_ok += ok;
    g_cfg.keys_bad += bad;
}

typedef struct { const char* key; int op; } SetKey;
static const SetKey SET_KEYS[] = {
    { "tema",                   OP_THEME },
    { "reach_distancia",        OP_REACH_DIST },
    { "kill_golpes_por_seg",    OP_KILL_HPS },
    { "kill_incluir_jugadores", OP_PLAYERS },
    { "aim_fuerza",             OP_AIM_STR },
    { "aim_fov",                OP_AIM_FOV },
    { "aim_solo_al_atacar",     OP_AIM_ATK },
    { "aim_fijar_objetivo",     OP_AIM_LOCK },
    { "aim_mantener",           OP_AIM_HOLD },
    { "aim_indicador",          OP_AIM_HUD },
    { "velocidad",              OP_SPEED_MUL }
};

static char g_saved[768];

static float snap_value(const Opcion* o, float v)
{
    int k;
    if (o->paso <= 0.0f) return v;
    if (v < o->min_v) v = o->min_v;
    if (v > o->max_v) v = o->max_v;
    k = (int)((v - o->min_v) / o->paso + 0.5f);
    v = o->min_v + (float)k * o->paso;
    if (v > o->max_v) v = o->max_v;
    return v;
}

static void set_op_value(Opcion* o, double v)
{
    if (o->tipo == TIPO_TOGGLE) { o->activo = (v != 0.0); return; }
    if (o->tipo == TIPO_CHOICE) {
        int k = (int)(v + 0.5);
        if (k < 0 || k > (int)(o->max_v + 0.5f)) k = 0;
        o->valor = (float)k;
        if (o == &g_ops[OP_THEME]) apply_theme(k);
        return;
    }
    if (o->tipo == TIPO_SLIDER) o->valor = snap_value(o, (float)v);
}

static bool set_apply_line(const char* key, const char* val)
{
    double v;
    size_t i;
    if (!parse_dec(val, &v)) return false;
    for (i = 0; i < sizeof(SET_KEYS) / sizeof(SET_KEYS[0]); i++) {
        if (strcmp(SET_KEYS[i].key, key) == 0) { set_op_value(&g_ops[SET_KEYS[i].op], v); return true; }
    }
    return false;
}

static void settings_build(char* dst, size_t cap)
{
    size_t i, n;
    int w = snprintf(dst, cap, "# Chara Edition: tus ajustes\n");
    n = (w > 0 && (size_t)w < cap) ? (size_t)w : cap - 1;
    for (i = 0; i < sizeof(SET_KEYS) / sizeof(SET_KEYS[0]); i++) {
        const Opcion* o = &g_ops[SET_KEYS[i].op];
        char val[24];
        if (o->tipo == TIPO_TOGGLE)      snprintf(val, sizeof(val), "%d", o->activo ? 1 : 0);
        else if (o->tipo == TIPO_CHOICE) snprintf(val, sizeof(val), "%d", (int)(o->valor + 0.5f));
        else if (o->decimales > 0)       snprintf(val, sizeof(val), "%.1f", (double)o->valor);
        else                             snprintf(val, sizeof(val), "%.0f", (double)o->valor);
        w = snprintf(dst + n, cap - n, "%s=%s\n", SET_KEYS[i].key, val);
        if (w < 0 || (size_t)w >= cap - n) break;
        n += (size_t)w;
    }
}

static void settings_load(void)
{
    int n, ok = 0, bad = 0;
    n = fs_read(CHARA_DIR "settings.txt", g_filebuf, (int)sizeof(g_filebuf) - 1);
    if (n > 0) {
        g_filebuf[n] = '\0';
        parse_lines(g_filebuf, n, set_apply_line, &ok, &bad);
    }
    settings_build(g_saved, sizeof(g_saved));
}

static void settings_save_if_dirty(void)
{
    char buf[768];
    settings_build(buf, sizeof(buf));
    if (strcmp(buf, g_saved) == 0) return;
    if (fs_write(CHARA_DIR "settings.txt", buf, (int)strlen(buf)) == 0)
        snprintf(g_saved, sizeof(g_saved), "%s", buf);
}

/* ================================================================
 *  3. DIBUJO DEL MENU
 * ================================================================ */
static bool g_draw_tried = false;
static bool g_font_owned = false;

static void draw_init(void)
{
    CellDbgFontConfig cfg;
    if (g_draw_tried) return;
    g_draw_tried = true;
    memset(&cfg, 0, sizeof(cfg));
    cfg.bufSize      = DBGFONT_BUF_CHARS;
    cfg.screenWidth  = SCREEN_W;
    cfg.screenHeight = SCREEN_H;
    g_font_owned = (cellDbgFontInit(&cfg) == CELL_OK);
}

static bool blank(const char* s)
{
    for (; *s; ++s) if (*s != ' ') return false;
    return true;
}

static void put_raw(float x, float y, uint32_t col, const char* s)
{
    cellDbgFontPrintf(x, y, TXT_SCALE, col, "%s", s);
}

static float put(float x, float y, uint32_t col, const char* s)
{
    if (!blank(s)) {
        if (OUTLINE > 0.0f) {
            put_raw(x - OUTLINE, y, C_OUTLINE, s);
            put_raw(x + OUTLINE, y, C_OUTLINE, s);
            put_raw(x, y - OUTLINE, C_OUTLINE, s);
            put_raw(x, y + OUTLINE, C_OUTLINE, s);
        }
        put_raw(x, y, col, s);
    }
    return x + (float)strlen(s) * CHAR_W;
}

static void pad_text(char* dst, size_t cap, const char* label, int indent, int width)
{
    size_t n = 0;
    int i;
    for (i = 0; i < indent && n + 1 < cap; i++) dst[n++] = ' ';
    for (; *label && (int)n < width && n + 1 < cap; label++) dst[n++] = *label;
    while ((int)n < width && n + 1 < cap) dst[n++] = ' ';
    dst[n] = '\0';
}

static void fmt_value(char* dst, size_t cap, const Opcion* o)
{
    if (o->decimales <= 0) snprintf(dst, cap, "%.0f%s", (double)o->valor, o->unidad);
    else                   snprintf(dst, cap, "%.1f%s", (double)o->valor, o->unidad);
}

static int bar_fill(const Opcion* o)
{
    float span = o->max_v - o->min_v;
    float t;
    if (span <= 0.0f) return 0;
    t = (o->valor - o->min_v) / span;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return (int)(t * (float)BAR_W + 0.5f);
}

static void draw_rule(float x, float y)
{
    char buf[ROW_W + 1];
    int i;
    buf[0] = '+';
    for (i = 1; i < ROW_W - 1; i++) buf[i] = '-';
    buf[ROW_W - 1] = '+';
    buf[ROW_W] = '\0';
    put(x, y, C_RULE, buf);
}

static void draw_toggle(float x, float y, const Opcion* o, bool sel)
{
    char lab[LABEL_W + 4];
    float cx = x;
    pad_text(lab, sizeof(lab), o->label, 0, LABEL_W);
    cx = put(cx, y, sel ? C_GOLD : C_DIM, sel ? "> " : "  ");
    cx = put(cx, y, !o->disponible ? C_NA : (sel ? C_GOLD : C_TEXT), lab);
    if (!o->disponible)    put(cx, y, C_NA,  "[N/A]");
    else if (o->activo)    put(cx, y, C_ON,  "[ON ]");
    else                   put(cx, y, C_OFF, "[OFF]");
}

static void draw_slider(float x, float y, const Opcion* o, bool sel)
{
    char lab[LABEL_W + 4], full[BAR_W + 2], empty[BAR_W + 2], val[24];
    int n, i;
    float cx = x;
    bool na = !o->disponible;

    pad_text(lab, sizeof(lab), o->label, 2, LABEL_W);
    n = bar_fill(o);
    for (i = 0; i < n; i++) full[i] = '#';
    full[n] = '\0';
    for (i = 0; i < BAR_W - n; i++) empty[i] = '-';
    empty[BAR_W - n] = '\0';
    fmt_value(val, sizeof(val), o);

    cx = put(cx, y, sel ? C_GOLD : C_DIM, sel ? "> " : "  ");
    cx = put(cx, y, na ? C_NA : (sel ? C_GOLD : C_TEXT), lab);
    cx = put(cx, y, C_DIM, "[");
    cx = put(cx, y, na ? C_NA : C_HEART, full);
    cx = put(cx, y, na ? C_NA : C_DIM, empty);
    cx = put(cx, y, C_DIM, "] ");
    put(cx, y, na ? C_NA : C_VALUE, val);
}

static void draw_choice(float x, float y, const Opcion* o, bool sel)
{
    char lab[LABEL_W + 4], val[32];
    float cx = x;
    int k = (int)(o->valor + 0.5f);
    if (k < 0 || k >= THEME_COUNT) k = 0;
    pad_text(lab, sizeof(lab), o->label, 0, LABEL_W);
    snprintf(val, sizeof(val), "< %s >", THEMES[k].name);
    cx = put(cx, y, sel ? C_GOLD : C_DIM, sel ? "> " : "  ");
    cx = put(cx, y, sel ? C_GOLD : C_TEXT, lab);
    put(cx, y, C_VALUE, val);
}

static void draw_action(float x, float y, const Opcion* o, bool sel)
{
    char lab[LABEL_W + 4];
    float cx = x;
    pad_text(lab, sizeof(lab), o->label, 0, LABEL_W);
    cx = put(cx, y, sel ? C_GOLD : C_DIM, sel ? "> " : "  ");
    cx = put(cx, y, sel ? C_GOLD : C_TEXT, lab);
    put(cx, y, sel ? C_GOLD : C_DIM, "[ X ]");
}

static int features_ready(int* total)
{
    static const int main_ops[] = { OP_REACH, OP_KILL, OP_AIM, OP_GOD,
                                    OP_FOOD, OP_NOFALL, OP_SPEED, OP_ANTIKB };
    const int t = (int)(sizeof(main_ops) / sizeof(main_ops[0]));
    int i, n = 0;
    for (i = 0; i < t; i++) if (g_ops[main_ops[i]].disponible) n++;
    *total = t;
    return n;
}

static void draw_menu(void)
{
    float x = MENU_X, y = MENU_Y, cx;
    int i, p, total, ready;
    char buf[64];
    const float title_x = x + 12.0f * CHAR_W;

    draw_init();

    draw_rule(x, y);                                              y += LINE_H;
    put(x, y, C_HEART, " .-. .-.    ");
    put(title_x, y, C_TITLE, "C H A R A");                         y += LINE_H;
    put(x, y, C_HEART, "(   V   )   ");
    put(title_x, y, C_ROSE, "E D I T I O N");                     y += LINE_H;
    put(x, y, C_HEART, " '.   .'    ");
    snprintf(buf, sizeof(buf), "v%s  by Ivan", MOD_VERSION);
    put(title_x, y, C_DIM, buf);                                  y += LINE_H;
    put(x, y, C_HEART, "   '.'      ");
    ready = features_ready(&total);
    if (!g_cfg.found) {
        put(title_x, y, C_WARN, "! no hay addresses.txt");
    } else if (ready == 0) {
        put(title_x, y, C_WARN, "! addresses.txt incompleto");
    } else {
        snprintf(buf, sizeof(buf), "%d/%d listas", ready, total);
        put(title_x, y, ready == total ? C_ON : C_WARN, buf);
    }
    y += LINE_H;
    draw_rule(x, y);                                              y += LINE_H;

    cx = x;
    for (p = 0; p < PAG_COUNT; p++) {
        if (p == g_menu.pagina) snprintf(buf, sizeof(buf), "[%s]", PAG_NAMES[p]);
        else                    snprintf(buf, sizeof(buf), " %s ", PAG_NAMES[p]);
        cx = put(cx, y, p == g_menu.pagina ? C_GOLD : C_DIM, buf);
        cx = put(cx, y, C_DIM, " ");
    }
    y += LINE_H;
    draw_rule(x, y);                                              y += LINE_H;

    for (i = 0; i < OP_COUNT; i++) {
        if (g_ops[i].pagina != g_menu.pagina) continue;
        if (g_ops[i].tipo == TIPO_TOGGLE)      draw_toggle(x, y, &g_ops[i], i == g_menu.sel);
        else if (g_ops[i].tipo == TIPO_SLIDER) draw_slider(x, y, &g_ops[i], i == g_menu.sel);
        else if (g_ops[i].tipo == TIPO_CHOICE) draw_choice(x, y, &g_ops[i], i == g_menu.sel);
        else                                   draw_action(x, y, &g_ops[i], i == g_menu.sel);
        y += LINE_H;
    }
    if (g_menu.pagina == PAG_EXTRA) {
        if (!g_cfg.found) {
            put(x, y, C_WARN, " addresses.txt: NO ENCONTRADO");
        } else if (g_cfg.keys_bad > 0) {
            snprintf(buf, sizeof(buf), " addresses.txt: %d ok, %d con error", g_cfg.keys_ok, g_cfg.keys_bad);
            put(x, y, C_WARN, buf);
        } else {
            snprintf(buf, sizeof(buf), " addresses.txt: %d claves", g_cfg.keys_ok);
            put(x, y, C_DIM, buf);
        }
        y += LINE_H;
        put(x, y, C_DIM, " " CHARA_DIR);
        y += LINE_H;
    }

    draw_rule(x, y);                                              y += LINE_H;
    if (g_menu.pagina == PAG_AIM) {
        snprintf(buf, sizeof(buf), " Aim: %s   Cambiar: %s", HOTKEY_AIM_TOGGLE_TEXT, HOTKEY_AIM_SWITCH_TEXT);
        put(x, y, C_DIM, buf);                                    y += LINE_H;
    } else {
        put(x, y, C_DIM, " D-Pad: mover / valor    X: on-off");   y += LINE_H;
    }
    put(x, y, C_DIM, " L1/R1: pestana    L3+R3: cerrar");

    cellDbgFontDraw();
}

static bool hud_visible(void)
{
    if (!g_ops[OP_AIM_HUD].activo) return false;
    return g_toast_frames > 0 || (g_ops[OP_AIM].disponible && g_ops[OP_AIM].activo);
}

static void draw_hud(void)
{
    float cx;
    draw_init();
    if (g_toast_frames > 0) {
        put(HUD_X, HUD_Y, g_toast_col, g_toast);
    } else {
        cx = put(HUD_X, HUD_Y, C_ON, "AIM ON");
        if (g_lock_base) put(cx, HUD_Y, C_GOLD, " [FIJO]");
    }
    cellDbgFontDraw();
}

/* ================================================================
 *  3.5  HOOK EN cellGcmSetFlip
 * ================================================================ */
typedef int32_t (*cellGcmSetFlip_t)(CellGcmContextData*, uint8_t);
static cellGcmSetFlip_t g_flip_orig   = NULL;
static uint32_t         g_flip_addr   = 0;
static uint32_t         g_flip_saved  = 0;
static uint32_t         g_flip_branch = 0;
static volatile bool    g_in_hook     = false;
static volatile bool    g_hook_ok     = false;

static void flush_icache(uint32_t addr)
{
    __asm__ volatile ("dcbf 0, %0\n"
                      "icbi 0, %0\n"
                      "sync\n"
                      "isync\n"
                      :: "r"(addr) : "memory");
}

static int32_t flip_hook(CellGcmContextData* ctx, uint8_t id);

static bool install_flip_hook(void)
{
    cellGcmSetFlip_t target_fn = static_cast<cellGcmSetFlip_t>(&cellGcmSetFlip);
    uint32_t target = (uint32_t)target_fn;
    uint32_t hook   = (uint32_t)&flip_hook;

    if (g_hook_ok) return true;
    if (target == 0 || hook == 0 || (target & 3) != 0) return false;

    g_flip_addr   = target;
    g_flip_orig   = (cellGcmSetFlip_t)target;
    g_flip_saved  = *(volatile uint32_t*)target;

    int32_t  delta = (int32_t)(hook - target);
    g_flip_branch = 0x48000000u | ((uint32_t)delta & 0x03FFFFFCu);

    *(volatile uint32_t*)target = g_flip_branch;
    flush_icache(target);
    g_hook_ok = true;
    return true;
}

static void uninstall_flip_hook(void)
{
    if (!g_hook_ok) return;
    *(volatile uint32_t*)g_flip_addr = g_flip_saved;
    flush_icache(g_flip_addr);
    g_hook_ok = false;
}

static void draw_safe(void)
{
    if (g_menu.abierto)            draw_menu();
    else if (hud_visible())        draw_hud();
}

static int32_t flip_hook(CellGcmContextData* ctx, uint8_t id)
{
    if (g_in_hook) {
        *(volatile uint32_t*)g_flip_addr = g_flip_saved;
        flush_icache(g_flip_addr);
        int32_t ret = g_flip_orig(ctx, id);
        *(volatile uint32_t*)g_flip_addr = g_flip_branch;
        flush_icache(g_flip_addr);
        return ret;
    }

    g_in_hook = true;
    draw_safe();
    g_in_hook = false;

    *(volatile uint32_t*)g_flip_addr = g_flip_saved;
    flush_icache(g_flip_addr);
    int32_t ret = g_flip_orig(ctx, id);
    *(volatile uint32_t*)g_flip_addr = g_flip_branch;
    flush_icache(g_flip_addr);

    return ret;
}

/* ================================================================
 *  4. CONTROL
 * ================================================================ */
static uint16_t g_btns = 0;
static uint16_t g_prev = 0;
static int      g_hold = 0;
static bool     g_game_alive = false;

static int read_pad(uint16_t* out)
{
    CellPadData d;
    memset(&d, 0, sizeof(d));
    if (cellPadGetData(0, &d) != CELL_OK) return -1;
    if (d.len < 4) return 0;
    *out = (uint16_t)((d.button[2] & 0xFF) | ((d.button[3] & 0xFF) << 8));
    return 1;
}

static int step_in_page(int from, int dir)
{
    int i = from, n;
    for (n = 0; n < OP_COUNT; n++) {
        i = (i + dir + OP_COUNT) % OP_COUNT;
        if (g_ops[i].pagina == g_menu.pagina) return i;
    }
    return from;
}

static int first_in_page(int page)
{
    int i;
    for (i = 0; i < OP_COUNT; i++) if (g_ops[i].pagina == page) return i;
    return 0;
}

static void change_page(int dir)
{
    g_menu.pagina = (g_menu.pagina + dir + PAG_COUNT) % PAG_COUNT;
    g_menu.sel = first_in_page(g_menu.pagina);
}

static void toggle_op(Opcion* o)
{
    if (!o->disponible) return;
    if (o->tipo == TIPO_TOGGLE) o->activo = !o->activo;
    else if (o->tipo == TIPO_ACTION && o == &g_ops[OP_RELOAD]) cfg_reload();
}

static void adjust_op(Opcion* o, int dir)
{
    if (!o->disponible) return;
    if (o->tipo == TIPO_CHOICE) {
        int n = (int)(o->max_v + 0.5f) + 1;
        int k = (int)(o->valor + 0.5f);
        k = (k + dir + n) % n;
        o->valor = (float)k;
        if (o == &g_ops[OP_THEME]) apply_theme(k);
        return;
    }
    if (o->tipo != TIPO_SLIDER || o->paso <= 0.0f) return;
    o->valor = snap_value(o, o->valor + (float)dir * o->paso);
}

static void menu_input(uint16_t btns, uint16_t nuevo)
{
    int dir = 0;
    bool fire;

    if (((btns & BTN_OPEN) == BTN_OPEN) && (nuevo & BTN_OPEN)) {
        g_menu.abierto = !g_menu.abierto;
        g_hold = 0;
        if (g_menu.abierto) cfg_reload();
        else                settings_save_if_dirty();
        return;
    }
    if (!g_menu.abierto) return;

    if (nuevo & BTN_UP)    g_menu.sel = step_in_page(g_menu.sel, -1);
    if (nuevo & BTN_DOWN)  g_menu.sel = step_in_page(g_menu.sel, +1);
    if (nuevo & BTN_L1)    change_page(-1);
    if (nuevo & BTN_R1)    change_page(+1);
    if (nuevo & BTN_CROSS) toggle_op(&g_ops[g_menu.sel]);

    if (btns & BTN_LEFT)       dir = -1;
    else if (btns & BTN_RIGHT) dir = +1;
    if (dir == 0) { g_hold = 0; return; }

    fire = (nuevo & (BTN_LEFT | BTN_RIGHT)) != 0;
    if (fire) {
        g_hold = 0;
    } else {
        g_hold++;
        if (g_hold > HOLD_DELAY && ((g_hold - HOLD_DELAY) % HOLD_RATE) == 0) fire = true;
    }
    if (fire) adjust_op(&g_ops[g_menu.sel], dir);
}

static bool chord(uint16_t btns, uint16_t nuevo, uint16_t combo)
{
    return ((btns & combo) == combo) && ((nuevo & combo) != 0);
}

static void hotkeys(uint16_t btns, uint16_t nuevo)
{
    if (chord(btns, nuevo, HOTKEY_AIM_TOGGLE)) {
        Opcion* a = &g_ops[OP_AIM];
        if (!a->disponible) {
            toast("AUTO-AIM: N/A (ver addresses.txt)", C_WARN);
        } else {
            a->activo = !a->activo;
            toast(a->activo ? "AUTO-AIM: ON" : "AUTO-AIM: OFF", a->activo ? C_ON : C_OFF);
        }
    }
    if (chord(btns, nuevo, HOTKEY_AIM_SWITCH)) g_switch_req = true;
}

static void input_update(uint16_t btns)
{
    uint16_t nuevo = (uint16_t)(btns & ~g_prev);
    g_prev = btns;
    hotkeys(btns, nuevo);
    menu_input(btns, nuevo);
}

/* ================================================================
 *  5. LOS TRUCOS
 * ================================================================ */
static bool  g_reach_on = false, g_reach_saved = false;
static float g_reach_orig = 0.0f;
static bool  g_spd_on = false, g_spd_saved = false;
static float g_spd_orig = 0.0f;
static float g_prev_hp = -1.0f;
static int   g_kb_frames = 0;
static int   g_ka_count = 0;

static void cheat_reach(void)
{
    bool on = g_ops[OP_REACH].disponible && g_ops[OP_REACH].activo;
    if (!HAVE_REACH) return;
    if (on) {
        if (!g_reach_on) g_reach_saved = rd_reach(ADDR_REACH, &g_reach_orig);
        if (g_reach_saved) wr_reach(ADDR_REACH, g_ops[OP_REACH_DIST].valor);
    } else if (g_reach_on && g_reach_saved) {
        wr_reach(ADDR_REACH, g_reach_orig);
    }
    g_reach_on = on;
}

static void cheat_god(void)
{
    uint32_t pb;
    float hp;
    if (!HAVE_GOD || !g_ops[OP_GOD].disponible || !g_ops[OP_GOD].activo) return;
    if (!get_player(&pb)) return;
    if (rd_f32(pb + OFF_HEALTH, &hp) && hp < MAX_HEALTH) {
        if (wr_f32(pb + OFF_HEALTH, MAX_HEALTH)) g_prev_hp = MAX_HEALTH;
    }
}

static void cheat_food(void)
{
    uint32_t pb;
    if (!HAVE_FOOD || !g_ops[OP_FOOD].disponible || !g_ops[OP_FOOD].activo) return;
    if (!get_player(&pb)) return;
    if (FOOD_IS_FLOAT) wr_f32(pb + OFF_FOOD, (float)MAX_FOOD);
    else               wr_u32(pb + OFF_FOOD, (uint32_t)MAX_FOOD);
    if (OFF_SATURATION != OFF_NONE) wr_f32(pb + OFF_SATURATION, (float)MAX_FOOD);
}

static void cheat_nofall(void)
{
    uint32_t pb;
    if (!HAVE_NOFALL || !g_ops[OP_NOFALL].disponible || !g_ops[OP_NOFALL].activo) return;
    if (!get_player(&pb)) return;
    wr_f32(pb + OFF_FALL_DIST, 0.0f);
}

static void cheat_speed(void)
{
    uint32_t pb;
    bool on = g_ops[OP_SPEED].disponible && g_ops[OP_SPEED].activo;
    if (!HAVE_SPEED) return;
    if (!get_player(&pb)) return;
    if (on) {
        if (!g_spd_on) g_spd_saved = rd_f32(pb + OFF_SPEED, &g_spd_orig);
        if (g_spd_saved) wr_f32(pb + OFF_SPEED, g_spd_orig * g_ops[OP_SPEED_MUL].valor);
    } else if (g_spd_on && g_spd_saved) {
        wr_f32(pb + OFF_SPEED, g_spd_orig);
    }
    g_spd_on = on;
}

static void cheat_antikb(void)
{
    uint32_t pb;
    float hp;
    if (!HAVE_ANTIKB || !g_ops[OP_ANTIKB].disponible) return;
    if (!get_player(&pb)) return;
    if (!rd_f32(pb + OFF_HEALTH, &hp)) return;
    if (g_ops[OP_ANTIKB].activo) {
        if (g_prev_hp >= 0.0f && hp < g_prev_hp - 0.01f) g_kb_frames = KB_FRAMES;
        if (g_kb_frames > 0) {
            wr_coord(pb + OFF_VEL_X, 0.0f);
            wr_coord(pb + OFF_VEL_Z, 0.0f);
            g_kb_frames--;
        }
    } else {
        g_kb_frames = 0;
    }
    g_prev_hp = hp;
}

typedef struct { uint32_t base; uint32_t id; float x, y, z, hp; bool is_player; } Ent;

static bool ent_list(uint32_t* list, int* count)
{
    uint32_t c;
    int n = MAX_ENTITIES;
    if (!HAVE_ENTITIES) return false;
    if (!rd_u32(ADDR_ENTITY_LIST_PTR, list) || !addr_ok(*list)) return false;
    if (ADDR_ENTITY_COUNT != ADDR_NONE) {
        if (!rd_u32(ADDR_ENTITY_COUNT, &c)) return false;
        if (c < (uint32_t)n) n = (int)c;
    } else if (ADDR_ENTITY_END != ADDR_NONE) {
        if (!rd_u32(ADDR_ENTITY_END, &c) || c < *list) return false;
        c = (c - *list) / (uint32_t)ENTITY_PTR_STRIDE;
        if (c < (uint32_t)n) n = (int)c;
    }
    *count = n;
    return true;
}

static bool ent_read(uint32_t list, int i, uint32_t player, Ent* e)
{
    uint32_t eb, t;
    if (!rd_u32(list + (uint32_t)i * (uint32_t)ENTITY_PTR_STRIDE, &eb)) return false;
    if (!addr_ok(eb) || eb == player) return false;
    if (!rd_coord(eb + OFF_ENT_X, &e->x) || !rd_coord(eb + OFF_ENT_Y, &e->y) ||
        !rd_coord(eb + OFF_ENT_Z, &e->z)) return false;
    e->hp = 1.0f;
    if (OFF_ENT_HEALTH != OFF_NONE) {
        if (!rd_f32(eb + OFF_ENT_HEALTH, &e->hp)) return false;
        if (e->hp <= 0.0f || e->hp > MAX_ENTITY_HP) return false;
    }
    if (!rd_u32(eb + OFF_ENT_TYPE, &t)) return false;
    e->id = 0;
    if (OFF_ENT_ID != OFF_NONE && !rd_u32(eb + OFF_ENT_ID, &e->id)) return false;
    e->base = eb;
    e->is_player = ((int32_t)t == (int32_t)ENT_TYPE_PLAYER);
    return true;
}

static bool read_player_pose(uint32_t pb, float* px, float* py, float* pz)
{
    return rd_coord(pb + OFF_POS_X, px) && rd_coord(pb + OFF_POS_Y, py) &&
           rd_coord(pb + OFF_POS_Z, pz);
}

static float look_angle(float yaw, float pit, float dx, float dy, float dz)
{
    float ry = yaw * DEG2RAD, rp = pit * DEG2RAD;
    float lx = -sinf(ry) * cosf(rp);
    float ly = -sinf(rp);
    float lz =  cosf(ry) * cosf(rp);
    float d = sqrtf(dx * dx + dy * dy + dz * dz);
    float dot;
    if (d < 0.001f) return 180.0f;
    dot = (lx * dx + ly * dy + lz * dz) / d;
    if (dot > 1.0f)  dot = 1.0f;
    if (dot < -1.0f) dot = -1.0f;
    return acosf(dot) * RAD2DEG;
}

static float wrap180(float a)
{
    a = fmodf(a, 360.0f);
    if (a > 180.0f)  a -= 360.0f;
    if (a < -180.0f) a += 360.0f;
    return a;
}

static void lock_release(void)
{
    g_lock_base = 0;
    g_lock_id = 0;
    g_lock_idle = 0;
    g_lock_lost = 0;
}

static void to_target(const Ent* e, float px, float py, float pz, float* dx, float* dy, float* dz)
{
    *dx = e->x - px;
    *dy = (e->y + TARGET_HEIGHT) - (py + EYE_HEIGHT);
    *dz = e->z - pz;
}

static bool pick_player(uint32_t list, int count, uint32_t pb, float px, float py, float pz,
                        float yaw, float pit, float cone, uint32_t exclude, Ent* out)
{
    int i;
    float best = cone;
    bool found = false;
    Ent e;
    for (i = 0; i < count; i++) {
        float dx, dy, dz, dist, ang;
        if (!ent_read(list, i, pb, &e) || !e.is_player || e.base == exclude) continue;
        to_target(&e, px, py, pz, &dx, &dy, &dz);
        dist = sqrtf(dx * dx + dy * dy + dz * dz);
        if (dist > AIM_RANGE || dist < 0.5f) continue;
        ang = look_angle(yaw, pit, dx, dy, dz);
        if (ang < best) { best = ang; *out = e; found = true; }
    }
    return found;
}

static bool find_locked(uint32_t list, int count, uint32_t pb, Ent* out)
{
    int i;
    for (i = 0; i < count; i++) {
        uint32_t p;
        if (!rd_u32(list + (uint32_t)i * (uint32_t)ENTITY_PTR_STRIDE, &p) || p != g_lock_base) continue;
        if (!ent_read(list, i, pb, out) || !out->is_player) return false;
        if (OFF_ENT_ID != OFF_NONE && out->id != g_lock_id) return false;
        return true;
    }
    return false;
}

static void aim_switch(uint32_t list, int count, uint32_t pb, float px, float py, float pz,
                       float yaw, float pit, bool lock_on)
{
    Ent e;
    uint32_t old = g_lock_base;
    if (!lock_on) { toast("FIJAR OBJETIVO: OFF", C_WARN); return; }
    /* v1.0: usa FOV slider (antes AIM_LOCK_CONE) para consistencia */
    if (pick_player(list, count, pb, px, py, pz, yaw, pit, g_ops[OP_AIM_FOV].valor, old, &e)) {
        g_lock_base = e.base; g_lock_id = e.id; g_lock_idle = 0; g_lock_lost = 0;
        toast(old ? "OBJETIVO CAMBIADO" : "OBJETIVO FIJADO", C_GOLD);
    } else {
        toast(old ? "SIN OTRO OBJETIVO" : "SIN OBJETIVOS", C_DIM);
    }
}

static void cheat_aim(void)
{
    uint32_t pb, list;
    int count;
    float px, py, pz, yaw, pit, dx, dy, dz, ang, t, ty, tp, ny, np;
    bool lock_on, armed, have = false;
    Ent e;

    if (!HAVE_AIM || !g_ops[OP_AIM].disponible) return;
    if (!g_ops[OP_AIM].activo) { lock_release(); g_switch_req = false; return; }

    if (!get_player(&pb) || !read_player_pose(pb, &px, &py, &pz) ||
        !rd_f32(pb + OFF_YAW, &yaw) || !rd_f32(pb + OFF_PITCH, &pit) ||
        !ent_list(&list, &count)) {
        lock_release();
        g_switch_req = false;
        return;
    }

    lock_on = g_ops[OP_AIM_LOCK].activo;
    if (!lock_on && g_lock_base) lock_release();

    if (g_switch_req) {
        g_switch_req = false;
        aim_switch(list, count, pb, px, py, pz, yaw, pit, lock_on);
    }

    armed = !g_ops[OP_AIM_ATK].activo || (g_btns & BTN_R1) != 0;
    if (!armed) {
        if (g_lock_base) {
            g_lock_idle++;
            if (g_lock_idle > (int)(g_ops[OP_AIM_HOLD].valor * (float)LOOP_HZ + 0.5f)) lock_release();
        }
        return;
    }
    g_lock_idle = 0;

    if (g_lock_base) {
        have = find_locked(list, count, pb, &e);
        if (have) {
            to_target(&e, px, py, pz, &dx, &dy, &dz);
            if (sqrtf(dx * dx + dy * dy + dz * dz) > AIM_LOCK_RANGE) have = false;
        }
        if (!have) lock_release();
    }
    if (!have) {
        have = pick_player(list, count, pb, px, py, pz, yaw, pit, g_ops[OP_AIM_FOV].valor, 0, &e);
        if (!have) return;
        if (lock_on) { g_lock_base = e.base; g_lock_id = e.id; g_lock_lost = 0; }
    }

    to_target(&e, px, py, pz, &dx, &dy, &dz);
    ang = look_angle(yaw, pit, dx, dy, dz);
    /* v1.0: usa FOV slider (antes AIM_LOCK_CONE) para tracking */
    if (ang > g_ops[OP_AIM_FOV].valor) {
        if (g_lock_base && ++g_lock_lost > AIM_LOST_FRAMES) lock_release();
        return;
    }
    g_lock_lost = 0;
    if (ang < AIM_DEADZONE) return;

    ty = atan2f(-dx, dz) * RAD2DEG;
    tp = -atan2f(dy, sqrtf(dx * dx + dz * dz)) * RAD2DEG;
    t = AIM_T_MIN + (g_ops[OP_AIM_STR].valor / 100.0f) * (AIM_T_MAX - AIM_T_MIN);
    ny = yaw + wrap180(ty - yaw) * t;
    np = pit + (tp - pit) * t;
    if (np < -90.0f) np = -90.0f;
    if (np >  90.0f) np =  90.0f;
    wr_f32(pb + OFF_YAW, ny);
    wr_f32(pb + OFF_PITCH, np);
}

static void cheat_kill(void)
{
    uint32_t pb, list;
    int count, i, hps, frames;
    float px, py, pz, range;
    bool players;
    Ent e;

    if (!HAVE_KILL || !g_ops[OP_KILL].disponible || !g_ops[OP_KILL].activo) { g_ka_count = 0; return; }

    hps = (int)(g_ops[OP_KILL_HPS].valor + 0.5f);
    if (hps < 1) hps = 1;
    frames = LOOP_HZ / hps;
    if (frames < 1) frames = 1;
    if (++g_ka_count < frames) return;
    g_ka_count = 0;

    if (!get_player(&pb) || !read_player_pose(pb, &px, &py, &pz)) return;
    if (!ent_list(&list, &count)) return;
    range = g_ops[OP_REACH].activo ? g_ops[OP_REACH_DIST].valor : KILL_DEFAULT_RANGE;
    players = g_ops[OP_PLAYERS].activo;

    for (i = 0; i < count; i++) {
        float dx, dy, dz, hp;
        if (!ent_read(list, i, pb, &e)) continue;
        if (e.is_player && !players) continue;
        dx = e.x - px; dy = e.y - py; dz = e.z - pz;
        if (sqrtf(dx * dx + dy * dy + dz * dz) > range) continue;
        hp = e.hp - KILL_DAMAGE;
        if (hp < 0.0f) hp = 0.0f;
        wr_f32(e.base + OFF_ENT_HEALTH, hp);
    }
}

static void restore_all(void)
{
    uint32_t pb;
    if (HAVE_REACH && g_reach_on && g_reach_saved) wr_reach(ADDR_REACH, g_reach_orig);
    if (HAVE_SPEED && g_spd_on && g_spd_saved && get_player(&pb)) wr_f32(pb + OFF_SPEED, g_spd_orig);
    g_reach_on = false;
    g_spd_on = false;
}

static void cfg_reload(void)
{
    int n;
    restore_all();
    lock_release();
    g_switch_req = false;
    g_prev_hp = -1.0f;
    g_kb_frames = 0;
    g_ka_count = 0;
    cfg_defaults(&g_cfg);
    n = fs_read(CHARA_DIR "addresses.txt", g_filebuf, (int)sizeof(g_filebuf) - 1);
    if (n >= 0) {
        g_filebuf[n] = '\0';
        g_cfg.found = 1;
        cfg_parse(g_filebuf, n);
    }
    init_ops();
}

static void chara_boot(void)
{
    cfg_defaults(&g_cfg);
    apply_theme(0);
    cfg_reload();
    settings_load();
}

/* ================================================================
 *  6. BUCLE PRINCIPAL
 * ================================================================ */
static void chara_frame(void)
{
    uint16_t b = 0;
    int r = read_pad(&b);

    if (r > 0) {
        g_game_alive = true;
        g_btns = b;
        input_update(b);
    } else if (r < 0) {
        g_game_alive = false;
        g_btns = 0;
        g_prev = 0;
    }

    if (!g_game_alive) return;

    cheat_reach();
    cheat_antikb();
    cheat_god();
    cheat_food();
    cheat_nofall();
    cheat_speed();
    cheat_aim();
    cheat_kill();

    if (g_toast_frames > 0) g_toast_frames--;
}

static volatile bool    g_running   = false;
static sys_ppu_thread_t g_thread;
static bool             g_thread_ok = false;

static void chara_thread(uint64_t arg)
{
    (void)arg;
    chara_boot();
    while (g_running) {
        chara_frame();
        sys_timer_usleep(LOOP_US);
    }
    settings_save_if_dirty();
    restore_all();
    if (g_font_owned) { cellDbgFontExit(); g_font_owned = false; }
    sys_ppu_thread_exit(0);
}

extern "C" int chara_start(size_t args, void* argp)
{
    int r;
    (void)args; (void)argp;

    boot_log();          /* <--- confirmacion de arranque */

    cfg_defaults(&g_cfg);
    apply_theme(0);
    g_running = true;
    r = sys_ppu_thread_create(&g_thread, chara_thread, 0, THREAD_PRIO, THREAD_STACK,
                              SYS_PPU_THREAD_CREATE_JOINABLE, "CharaEdition");
    if (r != CELL_OK) {
        g_running = false;
        return SYS_PRX_NO_RESIDENT;
    }
    g_thread_ok = true;

    /* Hook de cellGcmSetFlip DESACTIVADO temporalmente.
     * Sospecha: provoca inestabilidad del sistema (mando/trofeos) al
     * desincronizar el FIFO de la GPU. Cuando boot_log confirme que el
     * SPRX corre, se rediseñara el hook usando cellGcmSetPrepareFlip. */
    // install_flip_hook();

    return SYS_PRX_RESIDENT;
}

extern "C" int chara_stop(size_t args, void* argp)
{
    uint64_t ret = 0;
    (void)args; (void)argp;
    g_running = false;

    uninstall_flip_hook();

    if (g_thread_ok) {
        sys_ppu_thread_join(g_thread, &ret);
        g_thread_ok = false;
    }
    return CELL_OK;
}

/* newlib libm (acosf/fmodf/sqrtf) llama a __errno() para setear errno.
 * En PS3DK no está definida por defecto; la añadimos aquí. */
extern "C" int *__errno(void) { static int e = 0; return &e; }

#ifndef CHARA_MENU_H
#define CHARA_MENU_H

#include <stdint.h>

#define MOD_VERSION  "1.0"
#define CHARA_DIR    "/dev_hdd0/tmp/CharaEdition/"

/* ================================================================
 *  COLORES
 * ================================================================ */
#define COLOR_FORMAT_ABGR  1

#if COLOR_FORMAT_ABGR
#define RGBA(r, g, b, a) ((uint32_t)(((uint32_t)(a) << 24) | ((uint32_t)(b) << 16) | \
                                     ((uint32_t)(g) << 8)  |  (uint32_t)(r)))
#else
#define RGBA(r, g, b, a) ((uint32_t)(((uint32_t)(a) << 24) | ((uint32_t)(r) << 16) | \
                                     ((uint32_t)(g) << 8)  |  (uint32_t)(b)))
#endif

#define C_TITLE    RGBA(255, 255, 255, 255)
#define C_TEXT     RGBA(232, 232, 238, 255)
#define C_DIM      RGBA(139, 143, 163, 255)
#define C_ON       RGBA( 77, 255, 166, 255)
#define C_OFF      RGBA(122, 127, 148, 255)
#define C_NA       RGBA( 90,  94, 110, 255)
#define C_WARN     RGBA(255, 176,  32, 255)
#define C_OUTLINE  RGBA(  0,   0,   0, 210)

/* ================================================================
 *  TEMAS
 * ================================================================ */
#define THEME_COUNT 4
typedef struct {
    const char* name;
    uint32_t heart;
    uint32_t sub;
    uint32_t sel;
    uint32_t rule;
    uint32_t value;
} Pal;

static const Pal THEMES[THEME_COUNT] = {
    { "Chara",  RGBA(255,  51,  85, 255), RGBA(255, 143, 163, 255), RGBA(255, 209, 102, 255), RGBA(150,  60,  80, 255), RGBA(125, 220, 255, 255) },
    { "Menta",  RGBA( 43, 217, 196, 255), RGBA(142, 242, 227, 255), RGBA(255, 224, 138, 255), RGBA( 47, 127, 120, 255), RGBA(154, 215, 255, 255) },
    { "Sakura", RGBA(255, 111, 181, 255), RGBA(255, 179, 217, 255), RGBA(255, 227, 163, 255), RGBA(160,  74, 120, 255), RGBA(189, 227, 255, 255) },
    { "Noche",  RGBA(123, 140, 255, 255), RGBA(185, 194, 255, 255), RGBA(255, 209, 102, 255), RGBA( 74,  79, 154, 255), RGBA(125, 220, 255, 255) }
};

static Pal g_pal;

#define C_HEART    (g_pal.heart)
#define C_ROSE     (g_pal.sub)
#define C_GOLD     (g_pal.sel)
#define C_RULE     (g_pal.rule)
#define C_VALUE    (g_pal.value)

/* ================================================================
 *  POSICION Y TAMANO
 * ================================================================ */
#define MENU_X      0.025f
#define MENU_Y      0.040f
#define TXT_SCALE   0.62f
#define CHAR_W      0.0050f
#define LINE_H      0.0250f
#define OUTLINE     0.0007f

#define SCREEN_W    1280
#define SCREEN_H    720
#define DBGFONT_BUF_CHARS  8192

#define ROW_W       38
#define LABEL_W     18
#define BAR_W       8

/* ================================================================
 *  COMPORTAMIENTO
 * ================================================================ */
#define LOOP_US        33333
#define LOOP_HZ        30
#define HOLD_DELAY     18
#define HOLD_RATE      3
#define THREAD_PRIO    1500
#define THREAD_STACK   0x10000

/* ---- Auto-Aim: rango y suavizado ----
 * AIM_DEADZONE 2.0: si ya estas apuntando bien (menos de 2 grados),
 *   el aimbot no mueve. Antes era 0.6 y temblaba.
 * AIM_T_MIN / AIM_T_MAX: cuanta fraccion del angulo cierra por frame
 *   segun la "Fuerza" del slider. 0.02 = 2% por frame (suave),
 *   0.12 = 12% por frame (assist fuerte, pero no aimbot).
 */
#define AIM_RANGE      5.0f
#define AIM_DEADZONE   2.0f
#define AIM_T_MIN      0.02f
#define AIM_T_MAX      0.12f
#define KILL_DAMAGE    2.0f
#define KB_FRAMES      8

/* ---- Auto-Aim: objetivo fijo ---- */
#define AIM_LOCK_RANGE   5.0f
#define AIM_LOCK_CONE    30.0f   /* sin uso en v3.4 (usa FOV slider) */
#define AIM_LOST_FRAMES  45

/* ---- Indicador ---- */
#define HUD_X           MENU_X
#define HUD_Y           MENU_Y
#define TOAST_FRAMES    45

/* ================================================================
 *  BOTONES
 * ================================================================ */
#define BTN_SELECT     0x0001
#define BTN_L3         0x0002
#define BTN_R3         0x0004
#define BTN_START      0x0008
#define BTN_UP         0x0010
#define BTN_RIGHT      0x0020
#define BTN_DOWN       0x0040
#define BTN_LEFT       0x0080
#define BTN_L2         0x0100
#define BTN_R2         0x0200
#define BTN_L1         0x0400
#define BTN_R1         0x0800
#define BTN_TRIANGLE   0x1000
#define BTN_CIRCLE     0x2000
#define BTN_CROSS      0x4000
#define BTN_SQUARE     0x8000

#define BTN_OPEN       (BTN_L3 | BTN_R3)

/* ================================================================
 *  ATAJOS
 * ================================================================ */
#define HOTKEY_AIM_TOGGLE       (BTN_L2 | BTN_SQUARE)
#define HOTKEY_AIM_TOGGLE_TEXT  "L2+Cuadrado"
#define HOTKEY_AIM_SWITCH       (BTN_L2 | BTN_R3)
#define HOTKEY_AIM_SWITCH_TEXT  "L2+R3"

/* ================================================================
 *  ESTRUCTURA
 * ================================================================ */
enum { TIPO_TOGGLE = 0, TIPO_SLIDER = 1, TIPO_CHOICE = 2, TIPO_ACTION = 3 };
enum { PAG_COMBATE = 0, PAG_AIM, PAG_VIDA, PAG_MOVER, PAG_EXTRA, PAG_COUNT };

enum {
    OP_REACH = 0, OP_REACH_DIST, OP_KILL, OP_KILL_HPS, OP_PLAYERS,
    OP_AIM, OP_AIM_STR, OP_AIM_FOV, OP_AIM_ATK,
    OP_AIM_LOCK, OP_AIM_HOLD, OP_AIM_HUD,
    OP_GOD, OP_FOOD, OP_NOFALL,
    OP_SPEED, OP_SPEED_MUL, OP_ANTIKB,
    OP_THEME, OP_RELOAD,
    OP_COUNT
};

typedef struct {
    const char* label;
    int         tipo;
    int         pagina;
    bool        disponible;
    bool        activo;
    float       valor;
    float       min_v;
    float       max_v;
    float       paso;
    int         decimales;
    const char* unidad;
} Opcion;

typedef struct {
    bool abierto;
    int  pagina;
    int  sel;
} MenuState;

#endif /* CHARA_MENU_H */

#pragma once
#include <stdint.h>

/*
 * ================================================================
 *  CHARA EDITION - addresses.h (v3.4)
 * ================================================================
 *  Direcciones y offsets para Minecraft PS3.
 *
 *  IMPORTANTE:
 *   - Las direcciones de abajo son de 1.83. Para tu 1.84 puede
 *     que algunas no funcionen. El menu tiene la pestana EXTRA
 *     que te dice cuantas claves se cargaron.
 *   - Los #define de este archivo son la FUENTE DE VERDAD para
 *     los trucos. addresses.txt es OPCIONAL: si no existe, el
 *     menu dice "no hay addresses.txt" pero los trucos funcionan
 *     igual con estos valores.
 *   - Si quieres cambiar una direccion, edita este archivo y
 *     recompila (GitHub Actions). O crea addresses.txt con la
 *     misma clave = valor y recarga desde el menu.
 * ================================================================
 */

/* ================================================================
 *  ESTRUCTURA DE CONFIGURACION (la usa main.cpp)
 * ================================================================ */
typedef struct {
    int         found;          /* 1 si addresses.txt existe         */
    int         keys_ok;        /* lineas validas leidas             */
    int         keys_bad;       /* lineas con error                  */

    int         coord_is_double; /* 1 = posicion en double (8 bytes)  */
    int         reach_is_double; /* 1 = reach en double               */
    int         food_is_float;   /* 1 = comida en float               */

    uint32_t    addr_player_ptr;      /* puntero al objeto jugador    */
    uint32_t    addr_entity_list_ptr; /* puntero a la lista de entidades */
    uint32_t    addr_entity_count;    /* direccion del contador de entidades */
    uint32_t    addr_entity_end;      /* direccion del final de la lista */
    uint32_t    addr_reach;           /* direccion del valor de reach */

    uint32_t    off_pos_x;       /* offset X desde player base  */
    uint32_t    off_pos_y;       /* offset Y desde player base  */
    uint32_t    off_pos_z;       /* offset Z desde player base  */
    uint32_t    off_yaw;         /* offset yaw (horizontal)     */
    uint32_t    off_pitch;       /* offset pitch (vertical)     */
    uint32_t    off_health;      /* offset vida                 */
    uint32_t    off_food;        /* offset comida               */
    uint32_t    off_saturation;  /* offset saturacion           */
    uint32_t    off_fall_dist;   /* offset distancia de caida   */
    uint32_t    off_speed;       /* offset velocidad base       */
    uint32_t    off_vel_x;       /* offset velocidad X (knockback) */
    uint32_t    off_vel_z;       /* offset velocidad Z (knockback) */

    int         entity_ptr_stride; /* bytes entre entradas de la lista */
    int         max_entities;      /* maximo de entidades a recorrer   */

    uint32_t    off_ent_x;       /* offset X dentro de entidad  */
    uint32_t    off_ent_y;       /* offset Y dentro de entidad  */
    uint32_t    off_ent_z;       /* offset Z dentro de entidad  */
    uint32_t    off_ent_health;  /* offset vida de entidad      */
    uint32_t    off_ent_type;    /* offset tipo de entidad      */
    uint32_t    off_ent_id;      /* offset id de entidad        */

    int32_t     ent_type_player; /* valor de tipo que es "jugador" */
    uint32_t    mem_min;         /* inicio de memoria valida    */
    uint32_t    mem_max;         /* fin de memoria valida       */
} Cfg;

/* ================================================================
 *  VALORES ESPECIALES
 * ================================================================ */
#define OFF_NONE        0xFFFFu
#define ADDR_NONE       0u

/* ================================================================
 *  LIMITES DE MEMORIA
 * ================================================================ */
#define MEM_MIN         0x00010000u
#define MEM_MAX         0xC0000000u

/* ================================================================
 *  DIRECCIONES (1.83, probar en 1.84)
 * ================================================================ */

/* Puntero al jugador (de DownCraft 1.83):
 *   1.83: 0x013DC92C
 *   1.75: 0x013EC92C
 *   Para 1.84: prueba 0x013DC92C primero, luego 0x013DD92C, 0x013EC92C
 */
#define ADDR_PLAYER_PTR         0x013DC92C

/* Lista de entidades (guess, hay que verificar) */
#define ADDR_ENTITY_LIST_PTR    0x10B20000
#define ADDR_ENTITY_COUNT       0
#define ADDR_ENTITY_END         0

/* Reach (de All_Offsets 1.83/1.84) */
#define ADDR_REACH              0x00A71438

/* Config de la lista de entidades */
#define ENTITY_PTR_STRIDE       8
#define MAX_ENTITIES            128

/* ================================================================
 *  OFFSETS DEL JUGADOR (desde el puntero de ADDR_PLAYER_PTR)
 * ================================================================
 *  OJO: el juego real usa una cadena de punteros para la posicion
 *  (ver mas abajo). Estos offsets directos son un guess.
 * ================================================================ */
#define OFF_POS_X               0x040
#define OFF_POS_Y               0x044
#define OFF_POS_Z               0x048

#define OFF_YAW                 0x060
#define OFF_PITCH               0x064

#define OFF_HEALTH              0x0A0
#define OFF_FOOD                0x0B0
#define OFF_SATURATION          0x0B4
#define OFF_FALL_DIST           0x0E0

#define OFF_SPEED               0x0C0
#define OFF_VEL_X               0x0D0
#define OFF_VEL_Z               0x0D8

/* ================================================================
 *  OFFSETS DE ENTIDADES
 * ================================================================ */
#define OFF_ENT_X               0x020
#define OFF_ENT_Y               0x024
#define OFF_ENT_Z               0x028
#define OFF_ENT_HEALTH          0x050
#define OFF_ENT_TYPE            0x000
#define OFF_ENT_ID              0x000

/* ================================================================
 *  TIPOS DE ENTIDAD
 * ================================================================ */
#define ENT_TYPE_PLAYER         1
#define ENT_TYPE_NONE           -1

/* ================================================================
 *  CONSTANTES DEL JUEGO
 * ================================================================ */
#define MAX_HEALTH              20.0f
#define MAX_FOOD                20.0f
#define MAX_ENTITY_HP           1000.0f
#define KILL_DEFAULT_RANGE      5.0f
#define TARGET_HEIGHT           1.6f
#define EYE_HEIGHT              1.62f

/* ================================================================
 *  TIPOS DE DATOS
 * ================================================================ */
#define COORD_IS_DOUBLE         1
#define REACH_IS_DOUBLE         0
#define FOOD_IS_FLOAT           1

/* ================================================================
 *  MACROS DE DISPONIBILIDAD
 * ================================================================
 *  HAVE_* = 1 si la direccion esta configurada (no es 0/NONE).
 *  main.cpp las usa para mostrar [N/A] en vez de crashear.
 * ================================================================ */
#define HAVE_PLAYER         (ADDR_PLAYER_PTR != 0)
#define HAVE_REACH          (ADDR_REACH != 0)
#define HAVE_ENTITIES       (ADDR_ENTITY_LIST_PTR != 0)
#define HAVE_AIM            (HAVE_ENTITIES && OFF_YAW != OFF_NONE && OFF_PITCH != OFF_NONE)
#define HAVE_GOD            (HAVE_PLAYER && OFF_HEALTH != OFF_NONE)
#define HAVE_FOOD           (HAVE_PLAYER && OFF_FOOD != OFF_NONE)
#define HAVE_NOFALL         (HAVE_PLAYER && OFF_FALL_DIST != OFF_NONE)
#define HAVE_SPEED          (HAVE_PLAYER && OFF_SPEED != OFF_NONE)
#define HAVE_ANTIKB         (HAVE_PLAYER && OFF_VEL_X != OFF_NONE && OFF_VEL_Z != OFF_NONE)
#define HAVE_KILL           (HAVE_ENTITIES && OFF_ENT_HEALTH != OFF_NONE && OFF_ENT_TYPE != OFF_NONE)

/* ================================================================
 *  CADENA DE PUNTEROS PARA POSICION (referencia)
 * ================================================================
 *  El juego real usa esta cadena (de DownCraft 1.83):
 *    a = read UInt32 at 0x013DC92C
 *    b = read UInt32 at (a + 0x44)
 *    c = read UInt32 at (b + 0x90)
 *    X = read Double at (c + 0x08 * 0)
 *    Y = read Double at (c + 0x08 * 1)
 *    Z = read Double at (c + 0x08 * 2)
 *
 *  main.cpp NO usa esta cadena (usa pb + OFF_POS_X directo).
 *  Si la posicion no funciona, hay que modificar main.cpp.
 * ================================================================ */
#define POS_CHAIN_BASE          0x013DC92C
#define POS_CHAIN_1             0x044
#define POS_CHAIN_2             0x090
#define POS_STRIDE              0x008
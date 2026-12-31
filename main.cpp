#include <sys/prx.h>
#include <sys/moduleexport.h>
#include <sys/return_code.h>
#include <sys/ppu_thread.h>
#include <sys/timer.h>
#include <cell/pad.h>
#include <cell/dbgfont.h>
#include <cell/fs/cell_fs_file_api.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#include "addresses.h"
#include "menu.h"

static Cfg g_cfg;
static Opcion g_ops[OP_COUNT];
static MenuState g_menu = { false, PAG_COMBATE, OP_REACH };

#define DEG2RAD  0.017453292f
#define RAD2DEG  57.29578f

extern "C" int chara_start(size_t args, void* argp);
extern "C" int chara_stop(size_t args, void* argp);

SYS_MODULE_INFO(CharaEdition, 0, 1, 0);
SYS_MODULE_START(chara_start);
SYS_MODULE_STOP(chara_stop);

static void log_write(const char* path, const char* msg)
{
    int fd = -1;
    uint64_t nw = 0;
    if (cellFsOpen(path, CELL_FS_O_WRONLY | CELL_FS_O_CREAT | CELL_FS_O_TRUNC, &fd, NULL, 0) == CELL_OK) {
        cellFsWrite(fd, msg, (uint64_t)strlen(msg), &nw);
        cellFsClose(fd);
    }
}

static void chara_thread(uint64_t arg)
{
    (void)arg;
    log_write("/dev_hdd0/tmp/CharaEdition_thread.txt", "thread ok\n");
    while (1) {
        sys_timer_usleep(100000);
    }
    sys_ppu_thread_exit(0);
}

extern "C" int chara_start(size_t args, void* argp)
{
    int r;
    (void)args; (void)argp;
    log_write("/dev_hdd0/tmp/CharaEdition_boot.txt", "boot ok\n");
    r = sys_ppu_thread_create(NULL, chara_thread, 0, 1000, 0x10000,
                              SYS_PPU_THREAD_CREATE_JOINABLE, "CharaTest");
    if (r != CELL_OK) return SYS_PRX_NO_RESIDENT;
    return SYS_PRX_RESIDENT;
}

extern "C" int chara_stop(size_t args, void* argp)
{
    (void)args; (void)argp;
    return CELL_OK;
}

extern "C" int *__errno(void) { static int e = 0; return &e; }

#include <sys/prx.h>
#include <sys/moduleexport.h>
#include <sys/return_code.h>
#include <sys/ppu_thread.h>
#include <sys/timer.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

extern "C" int chara_start(size_t args, void* argp);
extern "C" int chara_stop(size_t args, void* argp);

SYS_MODULE_INFO(CharaEdition, 0, 1, 0);
SYS_MODULE_START(chara_start);
SYS_MODULE_STOP(chara_stop);

/* Llamadas directas al kernel (LV2). Disponibles desde el primer instante. */
extern "C" int sys_fs_open(const char* path, int flags, int* fd, int mode, const void* arg, uint64_t size);
extern "C" int sys_fs_write(int fd, const void* buf, uint64_t nbytes, uint64_t* nwritten);
extern "C" int sys_fs_close(int fd);

#define SYS_FS_O_WRONLY 0x0001
#define SYS_FS_O_CREAT  0x0040
#define SYS_FS_O_TRUNC  0x0200

/* newlib libm (acosf/fmodf/sqrtf) llama a __errno() para setear errno. */
extern "C" int *__errno(void) { static int e = 0; return &e; }

static void fs_write(const char* path, const char* msg)
{
    int fd = -1;
    uint64_t nw = 0;
    int ret;

    ret = sys_fs_open(path,
                      SYS_FS_O_WRONLY | SYS_FS_O_CREAT | SYS_FS_O_TRUNC,
                      &fd, 0666, NULL, 0);
    if (ret != 0 || fd < 0) return;

    sys_fs_write(fd, msg, (uint64_t)strlen(msg), &nw);
    sys_fs_close(fd);
}

static volatile bool g_running = false;
static sys_ppu_thread_t g_thread;
static bool g_thread_ok = false;

static void chara_thread(uint64_t arg)
{
    (void)arg;

    /* Espera 5 segundos para que Minecraft termine de inicializar sus librerias */
    sys_timer_usleep(5000000);

    fs_write("/dev_hdd0/tmp/CharaEdition_thread.txt", "thread ok\n");

    while (g_running) {
        /* Log simple cada segundo */
        fs_write("/dev_hdd0/tmp/CharaEdition_log.txt", "tick\n");
        sys_timer_usleep(1000000);
    }

    sys_ppu_thread_exit(0);
}

extern "C" int chara_start(size_t args, void* argp)
{
    int r;
    (void)args; (void)argp;

    /* No escribimos archivo aqui: el EBOOT aun no ha inicializado nada */
    g_running = true;
    r = sys_ppu_thread_create(&g_thread, chara_thread, 0, 1000, 0x4000,
                              SYS_PPU_THREAD_CREATE_JOINABLE, "CharaTest");
    if (r != 0) {
        g_running = false;
        return SYS_PRX_NO_RESIDENT;
    }
    g_thread_ok = true;

    return SYS_PRX_RESIDENT;
}

extern "C" int chara_stop(size_t args, void* argp)
{
    uint64_t ret = 0;
    (void)args; (void)argp;
    g_running = false;

    if (g_thread_ok) {
        sys_ppu_thread_join(g_thread, &ret);
        g_thread_ok = false;
    }
    return 0;
}

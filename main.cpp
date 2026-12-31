#include <sys/prx.h>
#include <sys/moduleexport.h>
#include <stddef.h>

extern "C" int chara_start(size_t args, void* argp);
extern "C" int chara_stop(size_t args, void* argp);

SYS_MODULE_INFO(CharaEdition, 0, 1, 0);
SYS_MODULE_START(chara_start);
SYS_MODULE_STOP(chara_stop);

extern "C" int chara_start(size_t args, void* argp) {
    (void)args;
    (void)argp;
    return 0;
}

extern "C" int chara_stop(size_t args, void* argp) {
    (void)args;
    (void)argp;
    return 0;
}

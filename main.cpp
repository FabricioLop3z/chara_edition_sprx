#include <sys/prx.h>
#include <sys/moduleexport.h>
#include <stddef.h>

SYS_MODULE_INFO(CharaTest, 0, 1, 0);

extern "C" int module_start(size_t args, void* argp) {
    (void)args;
    (void)argp;
    return 0;
}

extern "C" int module_stop(size_t args, void* argp) {
    (void)args;
    (void)argp;
    return 0;
}

SYS_MODULE_START(module_start);
SYS_MODULE_STOP(module_stop);

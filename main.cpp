#include <sys/prx.h>
#include <sys/moduleexport.h>
#include <stddef.h>

// Identidad del módulo (nombre, tipo, versión)
SYS_MODULE_INFO(CharaTest, 0, 1, 0);

// Funciones de entrada y salida
static int test_start(size_t args, void *argp) {
    (void)args; (void)argp;
    // Si quieres una prueba visual, podrías hacer un syscall simple aquí,
    // pero para este test de carga lo dejamos vacío.
    return SYS_PRX_RESIDENT;
}

static int test_stop(size_t args, void *argp) {
    (void)args; (void)argp;
    return SYS_PRX_STOP_OK;
}

// Macros que registran las funciones de inicio y parada
SYS_MODULE_START(test_start);
SYS_MODULE_STOP(test_stop);

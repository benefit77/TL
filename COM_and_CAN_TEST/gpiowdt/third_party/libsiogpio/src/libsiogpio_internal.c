#include "../include/libsiogpio_internal.h"

libsiogpio_OperationalPeculiarity _global_libsiogpio_operational_peculiarity = LIBSIOGPIO_OPERATIONAL_PECULIARITY_NONE;
#ifdef _DEBUG
void (*_global_libsiogpio_dbg_log_cb_func)(char*) = NULL;
#endif

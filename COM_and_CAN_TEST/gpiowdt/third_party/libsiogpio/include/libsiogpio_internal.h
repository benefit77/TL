#ifndef __libsiogpio_internal_h
#define __libsiogpio_internal_h

#include "libsiogpio.h"

#ifdef _DEBUG
    #define LIBSIOGPIO_DBG_LOG(log_line) _global_libsiogpio_dbg_log_cb_func != NULL ? (*_global_libsiogpio_dbg_log_cb_func)(log_line) : (void)0;
#else
    #define LIBSIOGPIO_DBG_LOG(log_line)
#endif

#ifdef __cplusplus
extern "C" {
#endif
    extern libsiogpio_OperationalPeculiarity _global_libsiogpio_operational_peculiarity;
#ifdef _DEBUG
    extern void (*_global_libsiogpio_dbg_log_cb_func)(char*);
#endif
#ifdef __cplusplus
}
#endif
#endif // __libsiogpio_internal_h

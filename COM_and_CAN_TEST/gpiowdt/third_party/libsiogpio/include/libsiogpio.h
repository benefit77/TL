// libsiogpio is not as comprehensive as its name may suggest,
// it specifically addresses 2 series of SIO (IT8xxx from ITE and NCT6xxx from Novoton),
// all SIO are more or less common and distinct, sio_common.h is an attempt to abstract their pecularities away, provide an unified interface
#ifndef __libsiogpio_h
#define __libsiogpio_h

#ifdef __cplusplus
    #include <cstdint>
#else
    #include <stdint.h>
    #include <stdbool.h>
#endif

// libsiogpio is designed to be static, a DLL version is solely serving for .NET P/Invoke purpose
#ifdef _MSC_VER
    #ifdef BUILD_LIBSIOGPIO_AS_DLL
        #define LIBSIOGPIO_API __declspec(dllexport)
    #else
        #define LIBSIOGPIO_API
    #endif
#elif defined(_WIN32)
    #define LIBSIOGPIO_API
#else
    #define LIBSIOGPIO_API __attribute__((visibility("default")))
#endif

typedef enum {
    LIBSIOGPIO_OPERATIONAL_PECULIARITY_NONE,
    LIBSIOGPIO_OPERATIONAL_PECULIARITY_K32
} libsiogpio_OperationalPeculiarity;

#ifdef __cplusplus
extern "C" {
#endif
    extern LIBSIOGPIO_API bool libsiogpio_Init();
    extern LIBSIOGPIO_API void libsiogpio_Deinit();
    extern LIBSIOGPIO_API void libsiogpio_SetOperationalPeculiarity(libsiogpio_OperationalPeculiarity op_peculiarity);

    extern LIBSIOGPIO_API void libsiogpio_GPIO_SetOutput(uint8_t gpio_pin_num, uint8_t level);
    extern LIBSIOGPIO_API uint8_t libsiogpio_GPIO_GetInput(uint8_t gpio_pin_num);

    extern LIBSIOGPIO_API void libsiogpio_Watchdog_SetTimeout(uint8_t timeout);
    extern LIBSIOGPIO_API void libsiogpio_Watchdog_StartTimer();
    extern LIBSIOGPIO_API void libsiogpio_Watchdog_StopTimer();
    extern LIBSIOGPIO_API void libsiogpio_Watchdog_RefreshTimer();
#ifdef _DEBUG
    extern LIBSIOGPIO_API void libsiogpio_Dbg_SetLogCallback(void (*cb_func)(char*));
#endif
#ifdef __cplusplus
}
#endif

#endif // __libsiogpio_h

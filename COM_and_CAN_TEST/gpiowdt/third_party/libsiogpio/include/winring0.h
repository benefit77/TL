#ifndef __winring0_h
#define __winring0_h

#ifdef __cplusplus
    #include <cstdint>
    #include <cstddef>
#else
    #include <stdbool.h>
    #include <stdint.h>
    #include <stddef.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif
    extern bool winring0_Init();
    extern void winring0_Deinit();
    extern void winring0_WriteToIoPortByte(uint16_t port, uint8_t value);
    extern uint8_t winring0_ReadFromIOPortByte(uint16_t port);
#ifdef __cplusplus
}
#endif

#endif // __winring0_h

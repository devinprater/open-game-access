/* spu_key_on.h — one voice key-on captured from the emulated SPU.
 *
 * The PS1 core watches the CPU's writes to the SPU key-on registers and
 * records the voice, its sample address and volume, and a window of the
 * stack it was triggered from. A reader that knows its game's fighter-object
 * pointers can find the owner of a sound in that stack window; a reader that
 * does not can ignore the events. The core only reports what the machine did.
 */
#ifndef OGA_SPU_KEY_ON_H
#define OGA_SPU_KEY_ON_H

#include <stdint.h>

#define OGA_SPU_KEYON_STACK 32

typedef struct OgaSpuKeyOn {
    unsigned long long frame;          /* emulated frames completed at the key-on */
    uint32_t sp;                       /* CPU stack pointer at the key-on */
    uint16_t voice;                    /* 0..23 */
    uint16_t start;                    /* start address in SPU RAM, 8-byte units */
    uint16_t pitch;
    uint16_t left;                     /* voice volume registers as set by the CPU */
    uint16_t right;
    uint32_t stack[OGA_SPU_KEYON_STACK]; /* words at sp + 0, 4, ... (0 outside RAM) */
} OgaSpuKeyOn;

#endif /* OGA_SPU_KEY_ON_H */

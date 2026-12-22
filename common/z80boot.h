/* z80boot.h - the Z80's program from the console's boot code, the same in both games. */
#ifndef COMMON_Z80BOOT_H
#define COMMON_Z80BOOT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The program at Z80 address 0000 starts with these bytes. */
bool z80_ram_holds(const uint8_t *code, size_t n);

/* The boot's start-up code, or the idle loop it leaves; never returns. Another program is fatal. */
void z80_boot_program(void);

#endif

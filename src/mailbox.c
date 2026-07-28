#include "mailbox.h"

int mbox_property_call(volatile u32 *buf)
{
    u32 addr = GPU_BUS_ALIAS | (u32)buf;   // alias L2 coerente per il VideoCore

    while (mmio_read(MBOX_STATUS) & MBOX_FULL)
        ;
    mmio_write(MBOX_WRITE, addr | 8u);     // canale 8 = property ARM->VC

    for (;;) {
        while (mmio_read(MBOX_STATUS) & MBOX_EMPTY)
            ;
        u32 resp = mmio_read(MBOX_READ);
        if ((resp & 0xFu) == 8u && (resp & ~0xFu) == addr)
            return buf[1] == 0x80000000u;
    }
}

#include "gpio.h"

void gpio_set_fsel(u32 pin, u32 fsel)
{
    u32 reg = GPFSEL0 + (pin / 10u) * 4u;
    u32 shift = (pin % 10u) * 3u;
    u32 val = mmio_read(reg);
    val &= ~(7u << shift);
    val |= (fsel & 7u) << shift;
    mmio_write(reg, val);
}

// Sequenza GPPUD/GPPUDCLK del BCM2835 (attese da datasheet: 150 cicli)
void gpio_set_pull(u32 pin, u32 pull)
{
    mmio_write(GPPUD, pull);
    usleep(10);
    mmio_write(GPPUDCLK0, 1u << pin);
    usleep(10);
    mmio_write(GPPUD, 0);
    mmio_write(GPPUDCLK0, 0);
}

u32 gpio_read(u32 pin)
{
    return (mmio_read(GPLEV0) >> pin) & 1u;
}

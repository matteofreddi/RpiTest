#ifndef GPIO_H
#define GPIO_H

#include "bcm2835.h"

#define GPIO_FSEL_INPUT  0u
#define GPIO_FSEL_ALT0   4u

#define GPIO_PULL_OFF    0u
#define GPIO_PULL_DOWN   1u
#define GPIO_PULL_UP     2u

void gpio_set_fsel(u32 pin, u32 fsel);
void gpio_set_pull(u32 pin, u32 pull);
u32  gpio_read(u32 pin);

#endif

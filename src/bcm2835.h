//
// bcm2835.h — mappa periferiche BCM2835 (Raspberry Pi 1) e accesso MMIO
//
#ifndef BCM2835_H
#define BCM2835_H

#include <stdint.h>

typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int16_t  s16;
typedef int32_t  s32;

#define PERI_BASE       0x20000000u        // BCM2835 (Pi 1)

// Alias bus GPU per indirizzi ARM passati al VideoCore (L2 coerente)
#define GPU_BUS_ALIAS   0x40000000u

// --- System timer (1 MHz) ---
#define ST_BASE         (PERI_BASE + 0x003000u)
#define ST_CLO          (ST_BASE + 0x04u)

// --- Clock manager ---
#define CM_BASE         (PERI_BASE + 0x101000u)
#define CM_PWMCTL       (CM_BASE + 0xA0u)
#define CM_PWMDIV       (CM_BASE + 0xA4u)
#define CM_HSMDIV       (CM_BASE + 0x8Cu)
#define CM_PASSWD       0x5A000000u
#define CM_CTL_ENAB     (1u << 4)
#define CM_CTL_BUSY     (1u << 7)
#define CM_SRC_PLLD     6u                 // 500 MHz

// Registri A2W del PLLH (pixel clock HDMI), offset dal CM_BASE
#define A2W_PLLH_CTRLR  (CM_BASE + 0x1960u)
#define A2W_PLLH_FRACR  (CM_BASE + 0x1A60u)
#define A2W_PLLH_ANA1   (CM_BASE + 0x1074u)
#define A2W_PLLH_PIX    (CM_BASE + 0x1560u)   // divisore di canale, 8 bit (0 = 256)

// --- GPIO ---
#define GPIO_BASE       (PERI_BASE + 0x200000u)
#define GPFSEL0         (GPIO_BASE + 0x00u)
#define GPFSEL4         (GPIO_BASE + 0x10u)
#define GPLEV0          (GPIO_BASE + 0x34u)
#define GPPUD           (GPIO_BASE + 0x94u)
#define GPPUDCLK0       (GPIO_BASE + 0x98u)

// --- PWM (audio analogico) ---
#define PWM_BASE        (PERI_BASE + 0x20C000u)
#define PWM_CTL         (PWM_BASE + 0x00u)
#define PWM_STA         (PWM_BASE + 0x04u)
#define PWM_RNG1        (PWM_BASE + 0x10u)
#define PWM_FIF1        (PWM_BASE + 0x18u)
#define PWM_RNG2        (PWM_BASE + 0x20u)

// --- Mailbox (canale 8, property tags) ---
#define MBOX_BASE       (PERI_BASE + 0x00B880u)
#define MBOX_READ       (MBOX_BASE + 0x00u)
#define MBOX_STATUS     (MBOX_BASE + 0x18u)
#define MBOX_WRITE      (MBOX_BASE + 0x20u)
#define MBOX_FULL       0x80000000u
#define MBOX_EMPTY      0x40000000u

// --- HDMI (VideoCore IV) ---
#define HDMI_BASE       (PERI_BASE + 0x902000u)
#define HD_BASE         (PERI_BASE + 0x808000u)

// Barriera dati ARM1176 (CP15): necessaria tra accessi a periferiche diverse
static inline void dmb(void)
{
    u32 zero = 0;
    __asm__ volatile ("mcr p15, 0, %0, c7, c10, 5" : : "r" (zero) : "memory");
}

static inline void mmio_write(u32 addr, u32 val)
{
    dmb();
    *(volatile u32 *)addr = val;
    dmb();
}

static inline u32 mmio_read(u32 addr)
{
    dmb();
    u32 val = *(volatile u32 *)addr;
    dmb();
    return val;
}

// Attesa in microsecondi sul system timer
static inline void usleep(u32 us)
{
    u32 start = mmio_read(ST_CLO);
    while ((u32)(mmio_read(ST_CLO) - start) < us)
        ;
}

#endif

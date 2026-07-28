//
// audio_pwm.c — audio analogico (jack 3.5mm) via PWM su GPIO40/GPIO45
//
// Clock PWM da PLLD (500 MHz) / 2 = 250 MHz; range = 250e6 / Fs
// (a 48 kHz: 5208, circa 12 bit di risoluzione). Entrambi i canali
// in modalità FIFO: i dati si scrivono interleaved (ch1, ch2).
//
#include "audio_pwm.h"
#include "gpio.h"

// bit di PWM_CTL
#define PWEN1  (1u << 0)
#define USEF1  (1u << 5)
#define CLRF1  (1u << 6)
#define PWEN2  (1u << 8)
#define USEF2  (1u << 13)
// bit di PWM_STA
#define STA_FULL1 (1u << 0)

static u32 pwm_range;

void pwm_audio_init(u32 sample_rate)
{
    // GPIO40 = PWM0_OUT, GPIO45 = PWM1_OUT (ALT0): instradati al jack
    gpio_set_fsel(40, GPIO_FSEL_ALT0);
    gpio_set_fsel(45, GPIO_FSEL_ALT0);

    // ferma il clock PWM e attendi che non sia più busy
    mmio_write(PWM_CTL, 0);
    mmio_write(CM_PWMCTL, CM_PASSWD | (mmio_read(CM_PWMCTL) & ~CM_CTL_ENAB));
    while (mmio_read(CM_PWMCTL) & CM_CTL_BUSY)
        ;

    // sorgente PLLD, divisore intero 2 -> 250 MHz
    mmio_write(CM_PWMDIV, CM_PASSWD | (2u << 12));
    mmio_write(CM_PWMCTL, CM_PASSWD | CM_SRC_PLLD);
    mmio_write(CM_PWMCTL, CM_PASSWD | CM_SRC_PLLD | CM_CTL_ENAB);
    usleep(100);

    pwm_range = 250000000u / sample_rate;
    mmio_write(PWM_RNG1, pwm_range);
    mmio_write(PWM_RNG2, pwm_range);

    mmio_write(PWM_CTL, CLRF1);
    usleep(10);
    mmio_write(PWM_CTL, PWEN1 | USEF1 | PWEN2 | USEF2);
}

void pwm_audio_write_frame(s16 left, s16 right)
{
    // da signed 16 bit a 0..range (unsigned, centrato)
    u32 l = ((u32)((s32)left  + 32768) * pwm_range) >> 16;
    u32 r = ((u32)((s32)right + 32768) * pwm_range) >> 16;

    while (mmio_read(PWM_STA) & STA_FULL1)
        ;
    mmio_write(PWM_FIF1, l);
    while (mmio_read(PWM_STA) & STA_FULL1)
        ;
    mmio_write(PWM_FIF1, r);
}

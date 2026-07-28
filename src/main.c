//
// main.c — generatore di barre colore PAL + tono 1 kHz
//          Raspberry Pi 1, bare metal
//
// Video: barre EBU su framebuffer 720x576 (HDMI o CVBS, sceglie il firmware).
// Audio: tono 1 kHz a -18 dBFS su jack (PWM) oppure su HDMI (MAI).
//
// Selezione uscita audio su GPIO25 (pin 22 del connettore P1):
//   - aperto (pull-up interno)  -> LINEA (jack 3.5mm)
//   - ponticello verso GND      -> HDMI
// La selezione viene letta solo al boot.
//
#include "bcm2835.h"
#include "gpio.h"
#include "fb.h"
#include "tone.h"
#include "audio_pwm.h"
#include "audio_hdmi.h"

#define SEL_GPIO 25u

void kernel_main(void)
{
    fb_init_and_draw_bars();

    gpio_set_fsel(SEL_GPIO, GPIO_FSEL_INPUT);
    gpio_set_pull(SEL_GPIO, GPIO_PULL_UP);
    usleep(1000);

    int use_hdmi = (gpio_read(SEL_GPIO) == 0);   // a GND -> HDMI

    if (use_hdmi && !hdmi_audio_init(SAMPLE_RATE))
        use_hdmi = 0;                            // ripiego sul jack
    if (!use_hdmi)
        pwm_audio_init(SAMPLE_RATE);

    for (;;) {
        s16 s = tone_next();
        if (use_hdmi)
            hdmi_audio_write_frame(s, s);
        else
            pwm_audio_write_frame(s, s);
    }
}

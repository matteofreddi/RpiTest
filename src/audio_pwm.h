#ifndef AUDIO_PWM_H
#define AUDIO_PWM_H

#include "bcm2835.h"

void pwm_audio_init(u32 sample_rate);
void pwm_audio_write_frame(s16 left, s16 right);   // bloccante (poll FIFO)

#endif

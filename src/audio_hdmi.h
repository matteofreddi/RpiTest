#ifndef AUDIO_HDMI_H
#define AUDIO_HDMI_H

#include "bcm2835.h"

// Ritorna 1 se l'audio HDMI è stato avviato, 0 se non disponibile
// (es. display in modalità DVI o clock non leggibili).
int  hdmi_audio_init(u32 sample_rate);
void hdmi_audio_write_frame(s16 left, s16 right);   // bloccante (poll FIFO MAI)

#endif

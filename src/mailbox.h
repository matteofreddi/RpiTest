#ifndef MAILBOX_H
#define MAILBOX_H

#include "bcm2835.h"

// Esegue una chiamata property (canale 8). buf deve essere allineato a 16 byte.
// Ritorna 1 se il firmware ha risposto con successo, 0 altrimenti.
int mbox_property_call(volatile u32 *buf);

#endif

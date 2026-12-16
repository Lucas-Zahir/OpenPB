#ifndef __KEY_H_
#define __KEY_H_

#include "NuMicro.h"

#define KEY_GPIO_PROT	PC
#define KEY_GPIO_PIN	BIT14
#define KEY				PC14	

#define KEY_BOOTLOADER_VALUE	0

void key_init(void);
uint8_t key_readvalue(void);

#endif
#include "key.h"

void key_init(void)
{
	GPIO_SetMode(PC,BIT14,GPIO_MODE_INPUT);
}

uint8_t key_readvalue(void)
{
	return KEY;
}

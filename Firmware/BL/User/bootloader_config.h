#ifndef __BOOTLOADER_CONFIG_H_
#define __BOOTLOADER_CONFIG_H_

#include "NuMicro.h"

#define APP_BASE_ADDR			(FMC_APROM_BASE + FMC_FLASH_PAGE_SIZE*8)	//APP程序从32KB的地方启动


#endif /* __BOOTLOADER_CONFIG_H_ */

#pragma ocne
#ifndef CPU_INFO_H
#define CPU_INFO_H

#include "types.h"

char *cpu_info_vendor_string();
char *cpu_info_processor_name_string();
u8    cpu_info_physaddrmax();
u8    cpu_info_linaddrmax();
bool  cpu_info_1gb_page();

void cpu_info_init();
void cpu_info_dump();

#endif // CPU_INFO_H

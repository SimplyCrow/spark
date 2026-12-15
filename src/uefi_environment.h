#pragma once
#ifndef UEFI_ENVIRONMENT_H
#define UEFI_ENVIRONMENT_H

#include "types.h"

void uefi_wait_for_input();

bool uefi_set_best_environment();

bool uefi_dump_graphic_modes();
bool uefi_dump_console_modes();

#endif // UEFI_ENVIRONMENT_H

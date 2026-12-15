#pragma once
#ifndef UEFI_ENVIRONMENT_H
#define UEFI_ENVIRONMENT_H

#include "types.h"

struct uefi_memory_map_t {
        u8    *data;
        size_t count;
        size_t stride;
};

void uefi_wait_for_input();

bool uefi_set_best_environment();

bool uefi_dump_graphic_modes();
bool uefi_dump_console_modes();

bool uefi_sanitized_memory_map(struct uefi_memory_map_t *map);
void uefi_dump_memory_map(struct uefi_memory_map_t map);
void uefi_dump_conventional_memory(struct uefi_memory_map_t map);
void uefi_dump_overlaps(struct uefi_memory_map_t map);

#endif // UEFI_ENVIRONMENT_H

#pragma once
#ifndef FILE_H
#define FILE_H

#include "types.h"

struct file_t {
        u8 *buffer;
        u64 size;
};

bool load_file(char16 *path, struct file_t *file);

#endif // FILE_H

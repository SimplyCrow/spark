#pragma once
#ifndef TYPES_H
#define TYPES_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include <efi.h>

typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

typedef int8_t  i8;
typedef int16_t i16;
typedef int32_t i32;
typedef int64_t i64;

typedef CHAR16 char16;

#define uw uefi_call_wrapper

#define BITMASK(n) ((1ULL << (n)) - 1ULL)
#define BITTEST(v, b) (((v) & (b)) != 0)
#define PTR_ALIGNED_TO_POWER(p, n) (((u64)(p) & ~BITMASK(n)) == (u64)(p))

extern EFI_HANDLE GLOBAL_IMAGE_HANDLE;

#endif // TYPES_H

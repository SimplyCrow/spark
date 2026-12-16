#pragma once
#ifndef CPU_H
#define CPU_H

#include "types.h"

#define CPUID_MAX_AND_VENDOR (0x00)

#define CPUID_EXT_MAX_VALUE       (0x80000000)
#define CPUID_EXT_SIG_AND_FEATURE (0x80000001)
#define CPUID_EXT_PROCESSOR_NAME0 (0x80000002)
#define CPUID_EXT_PROCESSOR_NAME1 (0x80000003)
#define CPUID_EXT_PROCESSOR_NAME2 (0x80000004)
#define CPUID_EXT_INFORMATION2    (0x80000008)

static inline void cpuid(u32 code, u32 *eax, u32 *ebx, u32 *ecx, u32 *edx);
static inline u64  get_cr0(void);
static inline void set_cr0(u64 value);
static inline u64  get_cr3(void);
static inline u64  get_cr4(void);
static inline u64  rdmsr(u32 msr);
static inline void wrmsr(u32 msr, u64 value);

static inline void cpuid(u32 code, u32 *eax, u32 *ebx, u32 *ecx, u32 *edx)
{
        __asm__ volatile (
                "cpuid"
                : "=a"(*eax), "=b"(*ebx), "=c"(*ecx), "=d"(*edx)
                : "a"(code)
        );
}

static inline u64 get_cr0(void)
{
        u64 cr0 = 0x00;
        __asm__ volatile (
                "movq %%cr0, %0"
                : "=r"(cr0)
                :
        );
        return cr0;
}

static inline void set_cr0(u64 value)
{
        __asm__ volatile (
                "movq %0, %%cr0"
                :
                : "r"(value)
        );
}

static inline u64 get_cr3(void)
{
        u64 cr3 = 0x00;
        __asm__ volatile (
                "movq %%cr3, %0"
                : "=r"(cr3)
                :
        );
        return cr3;
}

static inline u64 get_cr4(void)
{
        u64 cr4 = 0x00;
        __asm__ volatile (
                "movq %%cr4, %0"
                : "=r"(cr4)
                :
        );
        return cr4;
}

static inline u64 rdmsr(u32 msr)
{
        u32 lo, hi;
        __asm__ volatile (
                "rdmsr"
                : "=a"(lo), "=d"(hi)
                : "c"(msr)
        );
        return ((u64)hi << 32) | lo;
}

static inline void wrmsr(u32 msr, u64 value)
{
        u32 lo = (u32)value;
        u32 hi = (u32)(value >> 32);
        __asm__ volatile (
                "wrmsr"
                :
                : "c"(msr), "a"(lo), "d"(hi)
                : "memory"
        );
}

#endif // CPU_H

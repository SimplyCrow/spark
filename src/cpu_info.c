#include "cpu_info.h"

#include <efi.h>
#include <efilib.h>

#include "cpu.h"

static struct cpu_info_t {
        u32 cpuid_max;
        u32 cpuid_ext_max;

        char vendor[13];
        char processor_name[49];

        u8 physaddrmax;
        u8 linaddrmax;

        bool one_gigabyte_pages;
} CPUINFO = {0};

static bool INITIALIZED = false;

void cpu_info_init()
{
        if(INITIALIZED)
                return;

        INITIALIZED = true;

        u32 eax, ebx, ecx, edx;

        CPUINFO.vendor[12] = '\0';
        cpuid(CPUID_MAX_AND_VENDOR, &eax, (u32*)(CPUINFO.vendor + 0), (u32*)(CPUINFO.vendor + 8), (u32*)(CPUINFO.vendor + 4));
        CPUINFO.cpuid_max = eax;

        cpuid(CPUID_EXT_MAX_VALUE, &eax, &ebx, &ecx, &edx);
        CPUINFO.cpuid_ext_max = eax;

        CPUINFO.processor_name[48] = '\0';
        cpuid(CPUID_EXT_PROCESSOR_NAME0, (u32*)(CPUINFO.processor_name +  0), (u32*)(CPUINFO.processor_name +  4), (u32*)(CPUINFO.processor_name +  8), (u32*)(CPUINFO.processor_name + 12));
        cpuid(CPUID_EXT_PROCESSOR_NAME1, (u32*)(CPUINFO.processor_name + 16), (u32*)(CPUINFO.processor_name + 20), (u32*)(CPUINFO.processor_name + 24), (u32*)(CPUINFO.processor_name + 28));
        cpuid(CPUID_EXT_PROCESSOR_NAME2, (u32*)(CPUINFO.processor_name + 32), (u32*)(CPUINFO.processor_name + 36), (u32*)(CPUINFO.processor_name + 40), (u32*)(CPUINFO.processor_name + 44));

        cpuid(CPUID_EXT_INFORMATION2, &eax, &ebx, &ecx, &edx);
        CPUINFO.physaddrmax = eax & BITMASK(8);
        CPUINFO.linaddrmax  = (eax >> 8) & BITMASK(8);

        cpuid(CPUID_EXT_SIG_AND_FEATURE, &eax, &ebx, &ecx, &edx);
        CPUINFO.one_gigabyte_pages = BITTEST(edx, (1ULL << 26));
}

void cpu_info_dump()
{
        Print(u"*** CPU INFO ***\n");
        Print(u" * CPUID max:     0x%lx\n", CPUINFO.cpuid_max);
        Print(u" * CPUID EXT max: 0x%lx\n", CPUINFO.cpuid_ext_max);
        Print(u" * Vendor:        %a\n", CPUINFO.vendor);
        Print(u" * Processor:     %a\n", CPUINFO.processor_name);
        Print(u" * PHYSADDRMAX:   %u\n", CPUINFO.physaddrmax);
        Print(u" * LINADDRMAX:    %u\n", CPUINFO.linaddrmax);
        Print(u" * PAGE_1GB:      %b\n", CPUINFO.one_gigabyte_pages);
}

char *cpu_info_vendor_string()
{
        return CPUINFO.vendor;
}

char *cpu_info_processor_name_string()
{
        return CPUINFO.processor_name;
}

u8 cpu_info_physaddrmax()
{
        return CPUINFO.physaddrmax;
}

u8 cpu_info_linaddrmax()
{
        return CPUINFO.linaddrmax;
}

bool cpu_info_1gb_page()
{
        return CPUINFO.one_gigabyte_pages;
}

#include <efi.h>
#include <efilib.h>

#include "types.h"
#include "paging.h"
#include "cpu.h"
#include "file.h"
#include "elf_loader.h"
#include "uefi_environment.h"

struct File {
        UINT8 *buffer;
        UINT64 size;
};

EFI_HANDLE GLOBAL_IMAGE_HANDLE = NULL;

EFIAPI VOID parse_device_path(EFI_DEVICE_PATH_PROTOCOL *device_path);

EFIAPI VOID parse_device_path(EFI_DEVICE_PATH_PROTOCOL *device_path)
{
        static CHAR16 *TYPE_STRINGS[] = {
                u"None", u"Hardware", u"ACPI", u"Message", u"Media", u"BIOS Boot Specification"
        };

        for(EFI_DEVICE_PATH_PROTOCOL *iterator = device_path;
                iterator->Type != 0x7f;
                iterator = (EFI_DEVICE_PATH_PROTOCOL*)((UINT8*)iterator + ((UINTN)iterator->Length[0] | (UINTN)iterator->Length[1] << 8)))
        {
                Print(u"%s(%u): %s\n", TYPE_STRINGS[iterator->Type], iterator->SubType, (CHAR16*)iterator + 2);
        }
        Print(u"(End of Paths)\n");
}

EFI_STATUS efi_main(EFI_HANDLE image, EFI_SYSTEM_TABLE *systab)
{
        InitializeLib(image, systab);
        GLOBAL_IMAGE_HANDLE = image;

        uw(ST->ConIn->Reset, 2, ST->ConIn, FALSE);

        uefi_set_best_environment();

        uefi_dump_graphic_modes();
        uefi_dump_console_modes();

        UINTN map_key;
        UINTN  desc_count = 0;
        UINTN  desc_size = 0;
        UINT32 desc_version = 0;
        UINT8 *descs =
                (UINT8*)LibMemoryMap(&desc_count, &map_key, &desc_size, &desc_version);

        CHAR16 *TYPE_NAMES[] = {
                u"EfiReservedMemoryType", u"EfiLoaderCode", u"EfiLoaderData",
                u"EfiBootServicesCode", u"EfiBootServicesData", u"EfiRuntimeServicesCode",
                u"EfiRuntimeServicesData", u"EfiConventionalMemory", u"EfiUnusableMemory",
                u"EfiACPIReclaimMemory", u"EfiACPIMemoryNVS", u"EfiMemoryMappedIO",
                u"EfiMemoryMappedIOPortSpace", u"EfiPalCode", u"EfiPersistentMemory",
                u"EfiUnacceptedMemoryType", u"OUT OF BOUNDS"
        };

        UINT64 TYPE_AMOUNTS[EfiMaxMemoryType] = {0};

        Print(u"Type                          Size             Attributes\n");
        Print(u"============================= ================ ================\n");
        for(size_t i = 0; i < desc_count * desc_size; i += desc_size) {
                EFI_MEMORY_DESCRIPTOR *desc = (EFI_MEMORY_DESCRIPTOR*)&(descs[i]);
                if(desc->Type >= EfiMaxMemoryType) {
                        Print(u"Type >=EfiMaxMemoryType: %u >= %u\n", desc->Type, EfiMaxMemoryType);
                        uefi_wait_for_input();
                        return EFI_LOAD_ERROR;
                }

                TYPE_AMOUNTS[desc->Type] += desc->NumberOfPages * 4096;
                Print(u"%.-29s %.-16lx %.lx\n",
                                TYPE_NAMES[desc->Type],
                                desc->NumberOfPages * 4096,
                                desc->Attribute);
        }

        Print(u"\n");
        Print(u"Type                          Size            \n");
        Print(u"============================= ================\n");

        for(size_t i = 0; i < EfiMaxMemoryType; ++i)
        {
                Print(u"%.-29s %.-16lx\n",
                                TYPE_NAMES[i],
                                TYPE_AMOUNTS[i]);
        }

        Print(u"\n");

        struct file_t file;
        if(!load_file(u"\\EFI\\BOOT\\MAIN.ELF", &file)) {
                Print(u"Could not load executable file\n");
        } else {
                elf_dump(file);
        }

        uint64_t cr0 = get_cr0();
        uint64_t cr3 = get_cr3();
        uint64_t cr4 = get_cr4();
        uint64_t efer = rdmsr(0xc0000080);

        Print(u"CRO := 0x%lx\n", cr0);
        Print(u"CR3 := 0x%lx\n", cr3);
        Print(u"CR4 := 0x%lx\n", cr4);
        Print(u"IA32_EFER := 0x%lx\n", efer);


        uint32_t eax, ebx, ecx, edx;
        cpuid(0x00, &eax, &ebx, &ecx, &edx);
        Print(u"(CPUID) Max leaf: %u\n", eax);

        cpuid(0x80000000, &eax, &ebx, &ecx, &edx);
        Print(u"(CPUID) Max extended leaf: 0x%x\n", eax);

        char cpu_vendor[13];
        cpu_vendor[12] = '\0';
        cpuid(0x00, &eax, (uint32_t*)(cpu_vendor + 0), (uint32_t*)(cpu_vendor + 8), (uint32_t*)(cpu_vendor + 4));
        Print(u"(CPUID) CPU vendor: %a\n", cpu_vendor);

        cpuid(0x80000008, &eax, &ebx, &ecx, &edx);
        uint32_t max_phys_addr = eax & 0xff;
        uint32_t max_lin_addr  = (eax >> 8) & 0xff;

        Print(u"(CPUID) MAXPHYSADDR: %u\n", max_phys_addr);
        Print(u"(CPUID) MAXLINADDR:  %u\n", max_lin_addr);

        struct cpu_info_t cpu;
        cpu.physaddrmax = max_phys_addr;
        cpu.linaddrmax = max_lin_addr;
        uint64_t *plm4 = (uint64_t *)(cr3 & (BITMASK(cpu.physaddrmax - 12) << 12));
        Print(u"Page structure address: 0x%016lx\n", (uint64_t)plm4);

        dump_page_table(plm4, PG_PLM4, cpu);
        //dump_page_table((uint64_t*)(PG_GET_PHYSADDR(plm4[0], cpu.physaddrmax)), PG_PLM4, cpu);
        //dump_page_table((uint64_t*)PG_GET_PHYSADDR(((uint64_t*)(PG_GET_PHYSADDR(plm4[0], cpu.physaddrmax)))[0], cpu.physaddrmax), PG_PLM4, cpu);

        uefi_wait_for_input();

        //uw(RT->ResetSystem, 4, EfiResetCold, EFI_SUCCESS, 0, NULL);

        return EFI_SUCCESS;
}


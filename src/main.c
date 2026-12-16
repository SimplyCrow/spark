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
        cpu_info_init();

        if(!uefi_set_best_environment()) {
                Print(u"*** COULD NOT SET BEST ENVIRONMENT ***\n");
        }

        uefi_dump_graphic_modes();
        uefi_dump_console_modes();

        struct uefi_memory_map_t map;
        if(uefi_sanitized_memory_map(&map)) {
                uefi_dump_memory_map(map);
                uefi_dump_conventional_memory(map);
                uefi_dump_overlaps(map);
        } else {
                Print(u"Could not get memory map\n");
                uefi_wait_for_input();
                return EFI_ABORTED;
        }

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

        cpu_info_dump();

        struct page_table_t pt = page_table_create();
        page_table_dump(pt.plm4, PG_PLM4);
        page_table_map_new_pages(&pt, (void*)0x400000 - 128 * 0x1000, 2 + 128);
        page_table_address_trace(pt.plm4, (void*)0x401000);

        uefi_wait_for_input();

        uint64_t *plm4 = (uint64_t *)(cr3 & (BITMASK(cpu_info_physaddrmax() - 12) << 12));
        Print(u"Page structure address: 0x%016lx\n", (uint64_t)plm4);

        uefi_wait_for_input();

        //uw(RT->ResetSystem, 4, EfiResetCold, EFI_SUCCESS, 0, NULL);

        return EFI_SUCCESS;
}


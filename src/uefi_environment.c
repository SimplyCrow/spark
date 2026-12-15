#include "uefi_environment.h"

#include <efi.h>
#include <efilib.h>

static EFI_GRAPHICS_OUTPUT_PROTOCOL *get_gop()
{
        EFI_GRAPHICS_OUTPUT_PROTOCOL *gop;
        LibLocateProtocol(&gEfiGraphicsOutputProtocolGuid, (void**)&gop);
        return gop;
}

static EFI_SIMPLE_TEXT_OUT_PROTOCOL *get_sto()
{
        return ST->ConOut;
}

static bool set_best_graphics_mode()
{
        EFI_GRAPHICS_OUTPUT_PROTOCOL *gop = get_gop();
        if(!gop) {
                Print(u"ERROR: Could not locate EFI_GRAPHICS_OUTPUT_PROTOCOL\n");
                return false;
        }

        UINT32 best_mode   = gop->Mode->Mode;
        UINT32 best_width  = gop->Mode->Info->HorizontalResolution;
        UINT32 best_height = gop->Mode->Info->VerticalResolution;
        for(UINT32 i = 0; i < gop->Mode->MaxMode; ++i)
        {
                UINTN size_of_info;
                EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *info;
                EFI_STATUS status = uw(gop->QueryMode, 4, gop, i, &size_of_info, &info);
                if(EFI_ERROR(status)) {
                        continue;
                }

                if((u64)info->HorizontalResolution * (u64)info->VerticalResolution > (u64)best_width * (u64)best_height) {
                        best_mode   = i;
                        best_width  = info->HorizontalResolution;
                        best_height = info->VerticalResolution;
                }

                FreePool(info);
        }

        EFI_STATUS status = uw(gop->SetMode, 2, gop, best_mode);
        if(EFI_ERROR(status)) {
                Print(u"ERROR: Could not set graphics mode to mode %u (%r)\n", best_mode, status);
                return false;
        }

        return true;
}

static bool set_best_console_mode()
{
        EFI_SIMPLE_TEXT_OUT_PROTOCOL *sto = get_sto();
        if(!sto) {
                Print(u"ERROR: Could not locate EFI_SIMPLE_TEXT_OUT_PROTOCOL\n");
                return false;
        }

        UINTN columns;
        UINTN rows;

        UINT32 best_mode = sto->Mode->Mode;

        EFI_STATUS status = uw(sto->QueryMode, 4, sto, best_mode, &columns, &rows);
        if(EFI_ERROR(status)) {
                Print(u"ERROR: Could not set console mode to mode %u (%r)\n", best_mode, status);
                return false;
        }

        UINT32 best_width  = columns;
        UINT32 best_height = rows;

        Print(u"Console Modes: %u\n", sto->Mode->MaxMode);
        for(UINT32 i = 0; i < (UINT32)sto->Mode->MaxMode; ++i)
        {
                EFI_STATUS status = uw(sto->QueryMode, 4, sto, i, &columns, &rows);
                if(EFI_ERROR(status)) {
                        continue;
                }

                if((u64)columns * (u64)rows > (u64)best_width * (u64)best_height) {
                        best_mode   = i;
                        best_width  = columns;
                        best_height = rows;
                }
        }

        status = uw(sto->SetMode, 2, sto, best_mode);
        if(EFI_ERROR(status)) {
                Print(u"ERROR: Could not set console mode to mode %u (%r)\n", best_mode, status);
                return false;
        }

        return true;
}

void uefi_wait_for_input()
{
        UINTN EventIndex;
        EFI_STATUS Status = uw(BS->WaitForEvent, 3, 1, &ST->ConIn->WaitForKey, &EventIndex);
        if (EFI_ERROR(Status)) {
                return;
        }

        uw(ST->ConIn->ReadKeyStroke, 2, ST->ConIn, NULL);
}

bool uefi_set_best_environment()
{
        return set_best_console_mode() && set_best_graphics_mode();
}

bool uefi_dump_graphic_modes()
{
        EFI_GRAPHICS_OUTPUT_PROTOCOL *gop = get_gop();
        if(!gop) {
                Print(u"ERROR: Could not locate EFI_GRAPHICS_OUTPUT_PROTOCOL\n");
                return false;
        }

        Print(u"Graphic Modes: %u\n", gop->Mode->MaxMode);
        for(UINT32 i = 0; i < gop->Mode->MaxMode; ++i)
        {
                UINTN size_of_info;
                EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *info;
                EFI_STATUS status = uw(gop->QueryMode, 4, gop, i, &size_of_info, &info);
                if(EFI_ERROR(status)) {
                        Print(u"WARNING: (%r) Could not query graphics mode %u\n", status, i);
                        continue;
                }

                Print(u"%.2u:", i);
                Print((i == gop->Mode->Mode) ? u" * " : u"   ");
                Print(u"%ux%u\n", info->HorizontalResolution, info->VerticalResolution);
        }

        return true;
}

bool uefi_dump_console_modes()
{
        EFI_SIMPLE_TEXT_OUT_PROTOCOL *sto = get_sto();
        if(!sto) {
                Print(u"ERROR: Could not locate EFI_SIMPLE_TEXT_OUT_PROTOCOL\n");
                return false;
        }

        Print(u"Console Modes: %u\n", sto->Mode->MaxMode);
        for(UINT32 i = 0; i < (UINT32)sto->Mode->MaxMode; ++i)
        {
                UINTN columns;
                UINTN rows;
                EFI_STATUS status = uw(sto->QueryMode, 4, sto, i, &columns, &rows);
                if(EFI_ERROR(status)) {
                        Print(u"WARNING: (%r) Could not query console mode %u\n", status, i);
                        continue;
                }

                Print(u"%.2u:", i);
                Print((i == (UINT32)sto->Mode->Mode) ? u" * " : u"   ");
                Print(u"%ux%u\n", columns, rows);
        }

        return true;
}

static EFI_MEMORY_DESCRIPTOR *mm_entry(struct uefi_memory_map_t *map, size_t index)
{
        return (EFI_MEMORY_DESCRIPTOR*)&(map->data[index * map->stride]);
}

static void mm_sort_by_address(struct uefi_memory_map_t *map)
{
        for(size_t i = 1; i < map->count; ++i) {
                EFI_MEMORY_DESCRIPTOR key = *mm_entry(map, i);
                size_t j = i;
                while(j > 0 && mm_entry(map, j - 1)->PhysicalStart > key.PhysicalStart) {
                        *mm_entry(map, j) = *mm_entry(map, j - 1);
                        --j;
                }
                *mm_entry(map, j) = key;
        }
}

bool uefi_sanitized_memory_map(struct uefi_memory_map_t *map)
{
        if(!map) {
                Print(u"ERROR: NULL map pointer\n");
                return false;
        }

        UINTN map_key;
        UINTN  desc_count = 0;
        UINTN  desc_stride = 0;
        UINT32 desc_version = 0;
        UINT8 *descs = (UINT8*)LibMemoryMap(&desc_count, &map_key, &desc_stride, &desc_version);

        map->data   = descs;
        map->count  = desc_count;
        map->stride = desc_stride;

        mm_sort_by_address(map);

        return true;
}

void uefi_dump_memory_map(struct uefi_memory_map_t map)
{
        static CHAR16 *TYPE_NAMES[] = {
                u"EfiReservedMemoryType", u"EfiLoaderCode", u"EfiLoaderData",
                u"EfiBootServicesCode", u"EfiBootServicesData", u"EfiRuntimeServicesCode",
                u"EfiRuntimeServicesData", u"EfiConventionalMemory", u"EfiUnusableMemory",
                u"EfiACPIReclaimMemory", u"EfiACPIMemoryNVS", u"EfiMemoryMappedIO",
                u"EfiMemoryMappedIOPortSpace", u"EfiPalCode", u"EfiPersistentMemory",
                u"EfiUnacceptedMemoryType", u"OUT OF BOUNDS"
        };

        Print(u"Type                          Physical Address End Address   Size                Attributes\n");
        Print(u"============================= ================ ================ ================ ================\n");
        for(size_t i = 0; i < map.count; ++i) {
                EFI_MEMORY_DESCRIPTOR *desc = mm_entry(&map, i);
                if(desc->Type >= EfiMaxMemoryType) {
                        Print(u"Type >=EfiMaxMemoryType: %u >= %u\n", desc->Type, EfiMaxMemoryType);
                        uefi_wait_for_input();
                        return;
                }

                bool UC = BITTEST(desc->Attribute, EFI_MEMORY_UC);
                bool WC = BITTEST(desc->Attribute, EFI_MEMORY_WC);
                bool WT = BITTEST(desc->Attribute, EFI_MEMORY_WT);
                bool WB = BITTEST(desc->Attribute, EFI_MEMORY_WB);
                bool UCE = BITTEST(desc->Attribute, EFI_MEMORY_UCE);
                bool WP = BITTEST(desc->Attribute, EFI_MEMORY_WP);
                bool RP = BITTEST(desc->Attribute, EFI_MEMORY_RP);
                bool XP = BITTEST(desc->Attribute, EFI_MEMORY_XP);
                bool NV = BITTEST(desc->Attribute, EFI_MEMORY_NV);
                bool MORE_RELIABLE = BITTEST(desc->Attribute, EFI_MEMORY_MORE_RELIABLE);
                bool RO = BITTEST(desc->Attribute, EFI_MEMORY_RO);
                bool SP = BITTEST(desc->Attribute, EFI_MEMORY_SP);
                bool CPU_CRYPTO = BITTEST(desc->Attribute, EFI_MEMORY_CPU_CRYPTO);
                bool HOT_PLUGGABLE = BITTEST(desc->Attribute, EFI_MEMORY_HOT_PLUGGABLE);
                bool RUNTIME = BITTEST(desc->Attribute, EFI_MEMORY_RUNTIME);
                bool ISA_VALID = BITTEST(desc->Attribute, EFI_MEMORY_ISA_VALID);

                Print(u"%.-29s %.-16lx %.-16lx %.-16lx"
                      u"%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s\n",
                                TYPE_NAMES[desc->Type],
                                desc->PhysicalStart,
                                desc->PhysicalStart + desc->NumberOfPages * 4096 - 1,
                                desc->NumberOfPages * 4096,
                                UC ? u" UC " : u"",
                                WC ? u" WC " : u"",
                                WT ? u" WT " : u"",
                                WB ? u" WB " : u"",
                                UCE ? u" UCE " : u"",
                                WP ? u" WP " : u"",
                                RP ? u" RP " : u"",
                                XP ? u" XP " : u"",
                                NV ? u" NV " : u"",
                                MORE_RELIABLE ? u" MORE_RELIABLE " : u"",
                                RO ? u" RO " : u"",
                                SP ? u" SP " : u"",
                                CPU_CRYPTO ? u" CPU_CRYPTO " : u"",
                                HOT_PLUGGABLE ? u" HOT_PLUGGABLE " : u"",
                                RUNTIME ? u" RUNTIME " : u"",
                                ISA_VALID ? u" ISA_VALID " : u""
                );
        }
        Print(u"============================= ================ ================ ================ ================\n");
}

void uefi_dump_conventional_memory(struct uefi_memory_map_t map)
{
        Print(u"Physical Address End Address      Size             Attributes      <| Conventional Memory Map\n");
        Print(u"================ ================ ================ ================\n");
        for(size_t i = 0; i < map.count; ++i) {
                EFI_MEMORY_DESCRIPTOR *desc = mm_entry(&map, i);
                if(desc->Type >= EfiMaxMemoryType) {
                        Print(u"Type >=EfiMaxMemoryType: %u >= %u\n", desc->Type, EfiMaxMemoryType);
                        uefi_wait_for_input();
                        return;
                }

                if(desc->Type != EfiConventionalMemory) {
                        continue;
                }

                bool UC = BITTEST(desc->Attribute, EFI_MEMORY_UC);
                bool WC = BITTEST(desc->Attribute, EFI_MEMORY_WC);
                bool WT = BITTEST(desc->Attribute, EFI_MEMORY_WT);
                bool WB = BITTEST(desc->Attribute, EFI_MEMORY_WB);
                bool UCE = BITTEST(desc->Attribute, EFI_MEMORY_UCE);
                bool WP = BITTEST(desc->Attribute, EFI_MEMORY_WP);
                bool RP = BITTEST(desc->Attribute, EFI_MEMORY_RP);
                bool XP = BITTEST(desc->Attribute, EFI_MEMORY_XP);
                bool NV = BITTEST(desc->Attribute, EFI_MEMORY_NV);
                bool MORE_RELIABLE = BITTEST(desc->Attribute, EFI_MEMORY_MORE_RELIABLE);
                bool RO = BITTEST(desc->Attribute, EFI_MEMORY_RO);
                bool SP = BITTEST(desc->Attribute, EFI_MEMORY_SP);
                bool CPU_CRYPTO = BITTEST(desc->Attribute, EFI_MEMORY_CPU_CRYPTO);
                bool HOT_PLUGGABLE = BITTEST(desc->Attribute, EFI_MEMORY_HOT_PLUGGABLE);
                bool RUNTIME = BITTEST(desc->Attribute, EFI_MEMORY_RUNTIME);
                bool ISA_VALID = BITTEST(desc->Attribute, EFI_MEMORY_ISA_VALID);

                Print(u"%.-16lx %.-16lx %.-16lx"
                      u"%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s\n",
                                desc->PhysicalStart,
                                desc->PhysicalStart + desc->NumberOfPages * 4096 - 1,
                                desc->NumberOfPages * 4096,
                                UC ? u" UC " : u"",
                                WC ? u" WC " : u"",
                                WT ? u" WT " : u"",
                                WB ? u" WB " : u"",
                                UCE ? u" UCE " : u"",
                                WP ? u" WP " : u"",
                                RP ? u" RP " : u"",
                                XP ? u" XP " : u"",
                                NV ? u" NV " : u"",
                                MORE_RELIABLE ? u" MORE_RELIABLE " : u"",
                                RO ? u" RO " : u"",
                                SP ? u" SP " : u"",
                                CPU_CRYPTO ? u" CPU_CRYPTO " : u"",
                                HOT_PLUGGABLE ? u" HOT_PLUGGABLE " : u"",
                                RUNTIME ? u" RUNTIME " : u"",
                                ISA_VALID ? u" ISA_VALID " : u""
                );
        }
        Print(u"================ ================ ================ ================\n");
}

void uefi_dump_overlaps(struct uefi_memory_map_t map)
{
        if(map.count == 0) {
                return;
        }

        bool found_overlaps = false;
        Print(u"Overlaps:\n");
        for(size_t i = 0; i < map.count - 1; ++i) {
                EFI_MEMORY_DESCRIPTOR *current = mm_entry(&map, i);
                EFI_MEMORY_DESCRIPTOR *next = mm_entry(&map, i + 1);
                if(current->PhysicalStart + current->NumberOfPages * 4096 <= next->PhysicalStart) {
                        continue;
                }

                Print(u" * P: %.-16lx E: %.-16lx S: %.-16lx:\n", current->PhysicalStart, current->PhysicalStart + current->NumberOfPages * 4096 - 1, current->NumberOfPages * 4096);
                for(size_t j = i + 1; j < map.count; ++j) {
                        EFI_MEMORY_DESCRIPTOR *overlap = mm_entry(&map, j);
                        if(current->PhysicalStart + current->NumberOfPages * 4096 <= overlap->PhysicalStart) {
                                break;
                        }
                        Print(u"         * P: %.-16lx E: %.-16lx S: %.-16lx:\n", overlap->PhysicalStart, overlap->PhysicalStart + overlap->NumberOfPages * 4096 - 1, overlap->NumberOfPages * 4096);
                        found_overlaps = true;
                }
        }

        if(!found_overlaps) {
                Print(u" * NO OVERLAPS FOUND\n");
        }
}

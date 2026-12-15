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

                if(info->HorizontalResolution * info->VerticalResolution > best_width * best_height) {
                        best_mode   = i;
                        best_width  = info->HorizontalResolution;
                        best_height = info->VerticalResolution;
                }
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

                if(columns * rows > best_width * best_height) {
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
        return set_best_graphics_mode() && set_best_console_mode();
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

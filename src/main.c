#include <efi.h>
#include <efilib.h>
#include <elf.h>

#include <stdbool.h>

#define uw uefi_call_wrapper

typedef uint8_t u8;
typedef uint64_t u64;

struct File {
        UINT8 *buffer;
        UINT64 size;
};

struct CpuInfo {
        size_t physaddrmax;
        size_t linaddrmax;
};

#define BITMASK(n) ((1ULL << (n)) - 1ULL)
#define BITTEST(v, b) (((v) & (b)) != 0)

#define PG_BITMASK_PRESENT   (1ULL << 0ULL)
#define PG_BITMASK_R_W       (1ULL << 1ULL)
#define PG_BITMASK_U_S       (1ULL << 2ULL)
#define PG_BITMASK_PWT       (1ULL << 3ULL)
#define PG_BITMASK_PCD       (1ULL << 4ULL)
#define PG_BITMASK_ACCESSED  (1ULL << 5ULL)
#define PG_BITMASK_PAGE_SIZE (1ULL << 7ULL)
#define PG_BITMASK_NXE       (1ULL << 63ULL)
#define PG_GET_PHYSADDR(e, physaddrmax)   ((e) & (BITMASK((physaddrmax) - 12ULL) << 12ULL))

enum PageTableType {
        PG_PT,
        PG_PD,
        PG_PDPT,
        PG_PLM4,
        PG_PLM5,
};

static inline bool pg_present(uint64_t entry)
{
        return BITTEST(entry, PG_BITMASK_PRESENT);
}

static inline bool pg_read_write(uint64_t entry)
{
        return BITTEST(entry, PG_BITMASK_R_W);
}

static inline bool pg_user_supervisor(uint64_t entry)
{
        return BITTEST(entry, PG_BITMASK_U_S);
}

static inline bool pg_page_writethrough(uint64_t entry)
{
        return BITTEST(entry, PG_BITMASK_PWT);
}

static inline bool pg_page_cache_disable(uint64_t entry)
{
        return BITTEST(entry, PG_BITMASK_PCD);
}

static inline bool pg_accessed(uint64_t entry)
{
        return BITTEST(entry, PG_BITMASK_ACCESSED);
}

static inline bool pg_page_size(uint64_t entry)
{
        return BITTEST(entry, PG_BITMASK_PAGE_SIZE);
}

static inline bool pg_nxe(uint64_t entry)
{
        return BITTEST(entry, PG_BITMASK_NXE);
}

static inline void dump_page_table(u64 *page_table, enum PageTableType type, struct CpuInfo cpu)
{
        (void)page_table;
        if(type == PG_PLM5) {
                Print(u"Error: PG_PLM5 currently not supported\n");
                return;
        }

        if(type != PG_PLM4) {
                Print(u"Error: Page type dump not implemeneted\n");
                return;
        }

        bool not_present_streak = false;
        size_t start_not_present = 0;
        for(size_t i = 0; i < 512; ++i) {
                u64 e = page_table[i];
                if(!pg_present(e)) {
                        if(!not_present_streak) {
                                not_present_streak = true;
                                start_not_present = i;
                        }
                        continue;
                }

                if(not_present_streak) {
                        not_present_streak = false;
                        Print(u"* NOT PRESENT FROM %u to %u *\n", start_not_present, i - 1);
                }

                Print(u"* P: %b R/W; %b U/S: %b PWT: %b PCD: %b A: %b PS: %b NXE: %b PHYSADDR: 0x%016lx\n",
                        pg_present(e), pg_read_write(e), pg_user_supervisor(e), pg_page_writethrough(e),
                        pg_page_cache_disable(e), pg_accessed(e), pg_page_size(e), pg_nxe(e),
                        PG_GET_PHYSADDR(e, cpu.physaddrmax));
        }

        if(not_present_streak) {
                not_present_streak = false;
                Print(u"* NOT PRESENT FROM %u to %u *\n", start_not_present, 511);
        }
}

static inline void cpuid(uint32_t code, uint32_t *eax, uint32_t *ebx, uint32_t *ecx, uint32_t *edx)
{
        __asm__ volatile (
                "cpuid"
                : "=a"(*eax), "=b"(*ebx), "=c"(*ecx), "=d"(*edx)
                : "a"(code)
        );
}

static inline uint64_t get_cr0(void)
{
        uint64_t cr0 = 0x00;
        __asm__ volatile (
                "movq %%cr0, %0"
                : "=r"(cr0)
                :
        );
        return cr0;
}

static inline void set_cr0(uint64_t value)
{
        __asm__ volatile (
                "movq %0, %%cr0"
                :
                : "r"(value)
        );
}

static inline uint64_t get_cr3(void)
{
        uint64_t cr3 = 0x00;
        __asm__ volatile (
                "movq %%cr3, %0"
                : "=r"(cr3)
                :
        );
        return cr3;
}

static inline uint64_t get_cr4(void)
{
        uint64_t cr4 = 0x00;
        __asm__ volatile (
                "movq %%cr4, %0"
                : "=r"(cr4)
                :
        );
        return cr4;
}

static inline uint64_t rdmsr(uint32_t msr)
{
        uint32_t lo, hi;
        __asm__ volatile (
                "rdmsr"
                : "=a"(lo), "=d"(hi)
                : "c"(msr)
        );
        return ((uint64_t)hi << 32) | lo;
}

static inline void wrmsr(uint32_t msr, uint64_t value)
{
        uint32_t lo = (uint32_t)value;
        uint32_t hi = (uint32_t)(value >> 32);
        __asm__ volatile (
                "wrmsr"
                :
                : "c"(msr), "a"(lo), "d"(hi)
                : "memory"
        );
}

EFIAPI VOID wait_for_input(void);
EFIAPI EFI_FILE_HANDLE get_volume(EFI_HANDLE image);
EFIAPI UINT64 get_file_size(EFI_FILE_HANDLE file_handle);
EFIAPI EFI_STATUS load_file(EFI_FILE_HANDLE dir, CHAR16 *file_name, struct File *file);
EFIAPI VOID parse_device_path(EFI_DEVICE_PATH_PROTOCOL *device_path);
EFIAPI EFI_STATUS find_best_graphics_mode(EFI_GRAPHICS_OUTPUT_PROTOCOL *gop);
EFIAPI EFI_STATUS find_best_console_mode(EFI_SIMPLE_TEXT_OUT_PROTOCOL *sto);
EFIAPI VOID dump_graphics_modes(EFI_GRAPHICS_OUTPUT_PROTOCOL *gop);
EFIAPI VOID dump_console_modes(EFI_SIMPLE_TEXT_OUT_PROTOCOL *sto);
EFIAPI VOID decode_elf(struct File file);

EFIAPI VOID wait_for_input(void)
{
        uw(ST->ConIn->Reset, 2, gST->ConIn, FALSE);

        UINTN EventIndex;
        EFI_STATUS Status = uw(BS->WaitForEvent, 3, 1, &gST->ConIn->WaitForKey, &EventIndex);
        if (EFI_ERROR(Status)) {
                return;
        }

        Status = uw(ST->ConIn->ReadKeyStroke, 2, gST->ConIn, NULL);
}

EFIAPI EFI_FILE_HANDLE get_volume(EFI_HANDLE image)
{
        EFI_LOADED_IMAGE_PROTOCOL *loaded_image = NULL;
        EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *io_volume = NULL;
        EFI_FILE_HANDLE volume;
        uw(BS->HandleProtocol, 3, image, &gEfiLoadedImageProtocolGuid, (void **)&loaded_image);
        uw(BS->HandleProtocol, 3, loaded_image->DeviceHandle, &gEfiSimpleFileSystemProtocolGuid, (void**)&io_volume);
        uw(io_volume->OpenVolume, 2, io_volume, &volume);
        parse_device_path(loaded_image->FilePath);
        Print(u"Base address: 0x%lx\n", loaded_image->ImageBase);
        Print(u"Size: %lu\n", loaded_image->ImageSize);

        EFI_FILE_SYSTEM_INFO *file_system_info = LibFileSystemInfo(volume);
        Print(u"Volume: %s\n", file_system_info->VolumeLabel);

        return volume;
}

EFIAPI UINT64 get_file_size(EFI_FILE_HANDLE file_handle)
{
        EFI_FILE_INFO *file_info = LibFileInfo(file_handle);
        UINT64 size = file_info->FileSize;
        FreePool(file_info);
        return size;
}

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

EFIAPI EFI_STATUS load_file(EFI_FILE_HANDLE dir, CHAR16 *file_name, struct File *file)
{
        EFI_FILE_HANDLE file_handle;
        EFI_STATUS status = uw(dir->Open, 5, dir, &file_handle, file_name,
                EFI_FILE_MODE_READ,
                EFI_FILE_READ_ONLY
                | EFI_FILE_HIDDEN
                | EFI_FILE_SYSTEM);

        if(EFI_ERROR(status)) {
                Print(u"%r: Could not open file: %s\n", status, file_name);
                return EFI_ABORTED;
        }

        file->size = get_file_size(file_handle);
        file->buffer = AllocatePool(file->size);

        status = uw(file_handle->Read, 3, file_handle, &file->size, file->buffer);
        if(EFI_ERROR(status)) {
                Print(u"%r: Could not read file: %s\n", status, file_name);
                uw(file_handle->Close, 1, file_handle);
                return EFI_ABORTED;
        }

        uw(file_handle->Close, 1, file_handle);

        Print(u"Opened file: %s\n", file_name);

        return EFI_SUCCESS;
}

EFIAPI EFI_STATUS find_best_graphics_mode(EFI_GRAPHICS_OUTPUT_PROTOCOL *gop)
{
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
                Print(u"%r: Could not set graphics mode to %u\n", status, best_mode);
                return EFI_ABORTED;
        }
        return EFI_SUCCESS;
}

EFIAPI EFI_STATUS find_best_console_mode(EFI_SIMPLE_TEXT_OUT_PROTOCOL *sto)
{
        UINTN columns;
        UINTN rows;

        UINT32 best_mode = sto->Mode->Mode;

        EFI_STATUS status = uw(sto->QueryMode, 4, sto, best_mode, &columns, &rows);
        if(EFI_ERROR(status)) {
                Print(u"%r: Could not query current console mode %u\n", status, best_mode);
                return EFI_ABORTED;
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
                Print(u"%r: Could not set console mode to %u\n", status, best_mode);
                return EFI_ABORTED;
        }

        return EFI_SUCCESS;
}

EFIAPI VOID dump_graphics_modes(EFI_GRAPHICS_OUTPUT_PROTOCOL *gop)
{
        Print(u"Video Modes: %u\n", gop->Mode->MaxMode);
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
}

EFIAPI VOID dump_console_modes(EFI_SIMPLE_TEXT_OUT_PROTOCOL *sto)
{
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
}

#define EXPECT_ELF_HEADER(header, field, value) \
        do { \
                if((header)->field != value) { \
                        Print(u"ERROR: (Elf Header) Expected " #field " = " #value " got " #field " = %u\n", (header)->field); \
                        return; \
                } \
        } while(0)

#define EXPECT_NOT_ELF_HEADER(header, field, value) \
        do { \
                if((header)->field == value) { \
                        Print(u"ERROR: (Elf Header) Expected " #field " = " #value " got " #field " = %u\n", (header)->field); \
                        return; \
                } \
        } while(0)

EFIAPI VOID decode_program_headers(UINT8 *program_header_buffer, size_t stride, size_t ph_count)
{
        for(size_t i = 0, off = 0; i < ph_count; ++i, off += stride) {
                Elf64_Phdr *ph = (Elf64_Phdr *)(program_header_buffer + off);
                Print(u"T: 0x%x FO: 0x%x FS: 0x%x V: 0x%x VS: 0x%x\n",
                        ph->p_type, ph->p_offset, ph->p_filesz,
                        ph->p_vaddr, ph->p_memsz);
        }
}

EFIAPI VOID decode_elf(struct File file)
{
        // TODO: Add range checks
        Elf64_Ehdr *header = (Elf64_Ehdr*)file.buffer;
        if(header->e_ident[EI_MAG0] != 0x7f
                || header->e_ident[EI_MAG1] != 'E'
                || header->e_ident[EI_MAG2] != 'L'
                || header->e_ident[EI_MAG3] != 'F') {
                Print(u"ERROR: Invalid elf magic number\n");
        }

        EXPECT_ELF_HEADER(header, e_ident[EI_CLASS], ELFCLASS64);
        EXPECT_ELF_HEADER(header, e_ident[EI_DATA], ELFDATA2LSB);
        EXPECT_ELF_HEADER(header, e_ident[EI_VERSION], EV_CURRENT);
        EXPECT_ELF_HEADER(header, e_ident[EI_OSABI], ELFOSABI_NONE);
        EXPECT_ELF_HEADER(header, e_ident[EI_ABIVERSION], 0);
        EXPECT_ELF_HEADER(header, e_type, ET_EXEC);
        EXPECT_ELF_HEADER(header, e_machine, EM_X86_64);
        EXPECT_ELF_HEADER(header, e_version, EV_CURRENT);
        EXPECT_NOT_ELF_HEADER(header, e_phoff, 0);

        size_t ph_offset = header->e_phoff;
        size_t ph_stride = header->e_phentsize;
        size_t ph_count  = header->e_phnum;
        decode_program_headers(file.buffer + ph_offset, ph_stride, ph_count);
}

EFI_STATUS efi_main(EFI_HANDLE image, EFI_SYSTEM_TABLE *systab)
{
        InitializeLib(image, systab);

        EFI_GRAPHICS_OUTPUT_PROTOCOL *gop;
        LibLocateProtocol(&gEfiGraphicsOutputProtocolGuid, (void**)&gop);

        find_best_graphics_mode(gop);
        find_best_console_mode(systab->ConOut);

        dump_graphics_modes(gop);

        dump_console_modes(systab->ConOut);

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
                        wait_for_input();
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

        EFI_FILE_HANDLE volume = get_volume(image);

        struct File file;
        if(EFI_ERROR(load_file(volume, u"MAIN.ELF", &file))) {
                        Print(u"Could not load executable file\n");
        }

        decode_elf(file);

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

        struct CpuInfo cpu;
        cpu.physaddrmax = max_phys_addr;
        cpu.linaddrmax = max_lin_addr;
        uint64_t *plm4 = (uint64_t *)(cr3 & (BITMASK(cpu.physaddrmax - 12) << 12));
        Print(u"Page structure address: 0x%016lx\n", (uint64_t)plm4);

        dump_page_table(plm4, PG_PLM4, cpu);
        //dump_page_table((uint64_t*)(PG_GET_PHYSADDR(plm4[0], cpu.physaddrmax)), PG_PLM4, cpu);
        //dump_page_table((uint64_t*)PG_GET_PHYSADDR(((uint64_t*)(PG_GET_PHYSADDR(plm4[0], cpu.physaddrmax)))[0], cpu.physaddrmax), PG_PLM4, cpu);

        wait_for_input();

        //uw(RT->ResetSystem, 4, EfiResetCold, EFI_SUCCESS, 0, NULL);

        return EFI_SUCCESS;
}


#include "elf_loader.h"

#include <efilib.h>
#include <elf.h>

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

static void decode_program_headers(u8 *program_header_buffer, size_t stride, size_t ph_count)
{
        for(size_t i = 0, off = 0; i < ph_count; ++i, off += stride) {
                Elf64_Phdr *ph = (Elf64_Phdr *)(program_header_buffer + off);
                Print(u"T: 0x%x FO: 0x%x FS: 0x%x V: 0x%x VS: 0x%x\n",
                        ph->p_type, ph->p_offset, ph->p_filesz,
                        ph->p_vaddr, ph->p_memsz);
        }
}

void elf_dump(struct file_t file)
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

#include "paging.h"

#include <efi.h>
#include <efilib.h>

#define PG_BITMASK_PRESENT   (1ULL << 0ULL)
#define PG_BITMASK_R_W       (1ULL << 1ULL)
#define PG_BITMASK_U_S       (1ULL << 2ULL)
#define PG_BITMASK_PWT       (1ULL << 3ULL)
#define PG_BITMASK_PCD       (1ULL << 4ULL)
#define PG_BITMASK_ACCESSED  (1ULL << 5ULL)
#define PG_BITMASK_PAGE_SIZE (1ULL << 7ULL)
#define PG_BITMASK_NXE       (1ULL << 63ULL)
#define PG_ADDR_MASK(physaddrmax)         (BITMASK((physaddrmax) - 12ULL) << 12ULL)
#define PG_GET_PHYSADDR(e, physaddrmax)   ((e) & PG_ADDR_MASK(physaddrmax))

#define PAGE_ENTRY_COUNT (512)
#define PAGE_SIZE        (4096)

#define FLAG_P   (true)
#define FLAG_RW  (true)
#define FLAG_US  (true)
#define FLAG_PWT (true)
#define FLAG_PCD (true)
#define FLAG_PS  (true)

#define FLAG_NO_P   (false)
#define FLAG_NO_RW  (false)
#define FLAG_NO_US  (false)
#define FLAG_NO_PWT (false)
#define FLAG_NO_PCD (false)
#define FLAG_NO_PS  (false)

static inline bool pg_present(u64 entry)
{
        return BITTEST(entry, PG_BITMASK_PRESENT);
}

static inline bool pg_read_write(u64 entry)
{
        return BITTEST(entry, PG_BITMASK_R_W);
}

static inline bool pg_user_supervisor(u64 entry)
{
        return BITTEST(entry, PG_BITMASK_U_S);
}

static inline bool pg_page_writethrough(u64 entry)
{
        return BITTEST(entry, PG_BITMASK_PWT);
}

static inline bool pg_page_cache_disable(u64 entry)
{
        return BITTEST(entry, PG_BITMASK_PCD);
}

static inline bool pg_accessed(u64 entry)
{
        return BITTEST(entry, PG_BITMASK_ACCESSED);
}

static inline bool pg_page_size(u64 entry)
{
        return BITTEST(entry, PG_BITMASK_PAGE_SIZE);
}

static inline bool pg_nxe(u64 entry)
{
        return BITTEST(entry, PG_BITMASK_NXE);
}

static inline size_t pg_pe_index(u64 linear_address)
{
        return (linear_address >> 12) & BITMASK(9);
}

static inline size_t pg_pde_index(u64 linear_address)
{
        return (linear_address >> 21) & BITMASK(9);
}

static inline size_t pg_pdpe_index(u64 linear_address)
{
        return (linear_address >> 30) & BITMASK(9);
}

static inline size_t pg_plm4e_index(u64 linear_address)
{
        return (linear_address >> 39) & BITMASK(9);
}

static u64 pg_create_pt_entry(
        bool present, bool read_write,
        bool userspace, bool write_through,
        bool cache_disable, bool page_size,
        u64 address)
{
        u64 entry = 0;
        entry |= (present)       ? PG_BITMASK_PRESENT : 0;
        entry |= (read_write)    ? PG_BITMASK_R_W : 0;
        entry |= (userspace)     ? PG_BITMASK_U_S : 0;
        entry |= (write_through) ? PG_BITMASK_PWT : 0;
        entry |= (cache_disable) ? PG_BITMASK_PCD : 0;
        entry |= (page_size)     ? PG_BITMASK_PAGE_SIZE : 0;
        entry |= PG_GET_PHYSADDR(address, cpu_info_physaddrmax());
        return entry;
}

static void pg_default_fill_table(u64 *table)
{
        for(size_t i = 0; i < PAGE_ENTRY_COUNT; ++i) {
                table[i] = pg_create_pt_entry(FLAG_NO_P, FLAG_RW, FLAG_NO_US, FLAG_NO_PWT, FLAG_NO_PCD, FLAG_NO_PS, 0x00);
        }
}

static u64 pg_entry_address(u64 entry)
{
        return PG_GET_PHYSADDR(entry, cpu_info_physaddrmax());
}

static u64 pg_change_entry_address(u64 entry, u64 new_address)
{
        return (entry & ~PG_ADDR_MASK(cpu_info_physaddrmax())) | (new_address & PG_ADDR_MASK(cpu_info_physaddrmax()));
}

static u64 *pg_allocate_page()
{
        uint64_t address = 0;
        uw(BS->AllocatePages, 4, AllocateAnyPages, EfiLoaderData, 1, &address);
        return (u64*)address;
}

static u64 *pg_create_default_table()
{
        u64 *address = pg_allocate_page();
        pg_default_fill_table(address);
        return address;
}

struct page_table_t page_table_create()
{
        struct page_table_t pt;
        pt.plm4 = pg_create_default_table();
        return pt;
}

static bool pg_map_page(struct page_table_t *page_table, void *linear_address_pointer, void *physical_address_pointer)
{
        u64 linear_address = (u64)linear_address_pointer;

        size_t plm4e = pg_plm4e_index(linear_address);
        size_t pdpe  = pg_pdpe_index(linear_address);
        size_t pde   = pg_pde_index(linear_address);
        size_t pe    = pg_pe_index(linear_address);

        if(!pg_present(page_table->plm4[plm4e])) {
                u64 *new_pdpt = pg_create_default_table();
                page_table->plm4[plm4e] = pg_change_entry_address(page_table->plm4[plm4e], (u64)new_pdpt);
                page_table->plm4[plm4e] |= PG_BITMASK_PRESENT;
        }

        u64 *pdpt = (u64*)pg_entry_address(page_table->plm4[plm4e]);
        if(!pg_present(pdpt[pdpe])) {
                u64 *new_pdt = pg_create_default_table();
                pdpt[pdpe] = pg_change_entry_address(pdpt[pdpe], (u64)new_pdt);
                pdpt[pdpe] |= PG_BITMASK_PRESENT;
        }

        u64 *pdt = (u64*)pg_entry_address(pdpt[pdpe]);
        if(!pg_present(pdt[pde])) {
                u64 *new_pt = pg_create_default_table();
                pdt[pde] = pg_change_entry_address(pdt[pde], (u64)new_pt);
                pdt[pde] |= PG_BITMASK_PRESENT;
        }

        u64 *pt = (u64*)pg_entry_address(pdt[pde]);
        if(pg_present(pt[pe])) {
                Print(u"ERROR: Tried to map the same page twice: 0x%lx\n", linear_address);
                return false;
        }

        pt[pe] = pg_change_entry_address(pt[pe], (u64)physical_address_pointer);
        pt[pe] |= PG_BITMASK_PRESENT;

        //Print(u"Mapped page 0x%lx to 0x%lx\n", linear_address, (u64)physical_address_pointer);

        return true;
}

static bool pg_map_new_page(struct page_table_t *pt, void *linear_address_pointer)
{
        return pg_map_page(pt, linear_address_pointer, pg_allocate_page());
}

bool page_table_map_pages(struct page_table_t *pt, void *linear_address_pointer, void *physical_address_pointer, size_t count)
{
        if(!PTR_ALIGNED_TO_POWER(linear_address_pointer, 12)) {
                Print(u"ERROR: Tried to map unaligned page: 0x%lx\n", linear_address_pointer);
                return false;
        }

        if(!PTR_ALIGNED_TO_POWER(physical_address_pointer, 12)) {
                Print(u"ERROR: Tried to map unaligned physical page: 0x%lx\n", linear_address_pointer);
                return false;
        }

        for(size_t i = 0; i < count; ++i) {
                if(!pg_map_page(pt, linear_address_pointer + PAGE_SIZE * i, physical_address_pointer + PAGE_SIZE * i)) {
                        Print(u"ERROR: Corrupted memory map\n");
                        return false;
                }
        }

        return true;
}

bool page_table_map_new_pages(struct page_table_t *pt, void *linear_address_pointer, size_t count)
{
        if(!PTR_ALIGNED_TO_POWER(linear_address_pointer, 12)) {
                Print(u"ERROR: Tried to map unaligned page: 0x%lx\n", linear_address_pointer);
                return false;
        }

        for(size_t i = 0; i < count; ++i) {
                if(!pg_map_new_page(pt, linear_address_pointer + PAGE_SIZE * i)) {
                        Print(u"ERROR: Corrupted memory map\n");
                        return false;
                }
        }

        return true;
}

void page_table_dump(u64 *page_table, enum PageTableType type)
{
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
                        PG_GET_PHYSADDR(e, cpu_info_physaddrmax()));
        }

        if(not_present_streak) {
                not_present_streak = false;
                Print(u"* NOT PRESENT FROM %u to %u *\n", start_not_present, 511);
        }
}

void page_table_address_trace(u64 *plm4, void *linear_address_pointer)
{
        u64 linear_address = (u64)linear_address_pointer;
        size_t plm4e = pg_plm4e_index(linear_address);
        size_t pdpe  = pg_pdpe_index(linear_address);
        size_t pde   = pg_pde_index(linear_address);
        size_t pe    = pg_pe_index(linear_address);

        Print(u"Page trace for 0x%x:\n", linear_address_pointer);

        if(!pg_present(plm4[plm4e])) {
                Print(u" * PDPT NOT PRESENT\n");
                return;
        }

        u64 e = plm4[plm4e];
        Print(u" * PLM4: P: %b R/W; %b U/S: %b PWT: %b PCD: %b A: %b PS: %b NXE: %b PHYSADDR: 0x%016lx\n",
                        pg_present(e), pg_read_write(e), pg_user_supervisor(e), pg_page_writethrough(e),
                        pg_page_cache_disable(e), pg_accessed(e), pg_page_size(e), pg_nxe(e),
                        PG_GET_PHYSADDR(e, cpu_info_physaddrmax()));

        u64 *pdpt = (u64*)pg_entry_address(plm4[plm4e]);
        if(!pg_present(pdpt[pdpe])) {
                Print(u" * PDT NOT MAPPED\n");
                return;
        }

        e = pdpt[pdpe];
        Print(u" * PDPT: P: %b R/W; %b U/S: %b PWT: %b PCD: %b A: %b PS: %b NXE: %b PHYSADDR: 0x%016lx\n",
                        pg_present(e), pg_read_write(e), pg_user_supervisor(e), pg_page_writethrough(e),
                        pg_page_cache_disable(e), pg_accessed(e), pg_page_size(e), pg_nxe(e),
                        PG_GET_PHYSADDR(e, cpu_info_physaddrmax()));

        u64 *pdt = (u64*)pg_entry_address(pdpt[pdpe]);
        if(!pg_present(pdt[pde])) {
                Print(u" * PT NOT MAPPED\n");
                return;
        }

        e = pdt[pde];
        Print(u" * PDT:  P: %b R/W; %b U/S: %b PWT: %b PCD: %b A: %b PS: %b NXE: %b PHYSADDR: 0x%016lx\n",
                        pg_present(e), pg_read_write(e), pg_user_supervisor(e), pg_page_writethrough(e),
                        pg_page_cache_disable(e), pg_accessed(e), pg_page_size(e), pg_nxe(e),
                        PG_GET_PHYSADDR(e, cpu_info_physaddrmax()));

        u64 *pt = (u64*)pg_entry_address(pdt[pde]);
        if(!pg_present(pt[pe])) {
                Print(u"ERROR: PAGE NOT MAPPED\n");
                return;
        }

        e = pt[pe];
        Print(u" * PT:   P: %b R/W; %b U/S: %b PWT: %b PCD: %b A: %b PS: %b NXE: %b PHYSADDR: 0x%016lx\n",
                        pg_present(e), pg_read_write(e), pg_user_supervisor(e), pg_page_writethrough(e),
                        pg_page_cache_disable(e), pg_accessed(e), pg_page_size(e), pg_nxe(e),
                        PG_GET_PHYSADDR(e, cpu_info_physaddrmax()));

        Print(u" * OFF:  0x%lx\n", linear_address & BITMASK(12));
}

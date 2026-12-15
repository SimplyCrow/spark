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
#define PG_GET_PHYSADDR(e, physaddrmax)   ((e) & (BITMASK((physaddrmax) - 12ULL) << 12ULL))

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

void dump_page_table(u64 *page_table, enum PageTableType type, struct cpu_info_t cpu)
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
                        PG_GET_PHYSADDR(e, cpu.physaddrmax));
        }

        if(not_present_streak) {
                not_present_streak = false;
                Print(u"* NOT PRESENT FROM %u to %u *\n", start_not_present, 511);
        }
}

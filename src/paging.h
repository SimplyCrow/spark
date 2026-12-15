#pragma once
#ifndef PAGING_H
#define PAGING_H

#include "types.h"
#include "cpu_info.h"

enum PageTableType {
        PG_PT,
        PG_PD,
        PG_PDPT,
        PG_PLM4,
        PG_PLM5,
};

void dump_page_table(u64 *page_table, enum PageTableType type, struct cpu_info_t cpu);

#endif // PAGING_H

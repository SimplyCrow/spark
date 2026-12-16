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

struct page_table_t {
        u64 *plm4;
};

struct page_table_t page_table_create();

bool page_table_map_pages(struct page_table_t *pt, void *linear_address_pointer, void *physical_address_pointer, size_t count);
bool page_table_map_new_pages(struct page_table_t *pt, void *linear_address_pointer, size_t count);

void page_table_dump(u64 *page_table, enum PageTableType type);
void page_table_address_trace(u64 *plm4, void *linear_address_pointer);

#endif // PAGING_H

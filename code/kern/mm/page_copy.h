#ifndef __KERN_MM_PAGE_COPY_H__
#define __KERN_MM_PAGE_COPY_H__

#include <pmm.h>

struct page_copy_ops {
    int (*copy)(pde_t *to, pde_t *from, uintptr_t addr, pte_t *src);
    int (*write_fault)(pde_t *pgdir, uintptr_t addr, pte_t *pte);
};

extern const struct page_copy_ops cow_ops;
extern const struct page_copy_ops *const page_copy;
int copy_private_page(pde_t *to, uintptr_t addr, struct Page *src, uint32_t perm);

#endif

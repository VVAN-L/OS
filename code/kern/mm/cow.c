#include <page_copy.h>
#include <error.h>

// 使用 RISC-V 页表项的软件保留位。
#define PTE_COW 0x100

static int cow_copy(pde_t *to, pde_t *from, uintptr_t addr, pte_t *src)
{
    uint32_t perm = *src & (PTE_USER | PTE_COW);
    if (perm & PTE_W) {
        perm = (perm & ~PTE_W) | PTE_COW;
    }
    int ret = page_insert(to, pte2page(*src), addr, perm);
    if (ret == 0 && (*src & PTE_W)) {
        *src = (*src & ~PTE_W) | PTE_COW;
        tlb_invalidate(from, addr);
    }
    return ret;
}

static int cow_write_fault(pde_t *pgdir, uintptr_t addr, pte_t *pte)
{
    if (!(*pte & PTE_V) || !(*pte & PTE_COW)) {
        return -E_FAULT;
    }
    struct Page *page = pte2page(*pte);
    uint32_t perm = (*pte & PTE_USER) | PTE_W;
    if (page_ref(page) > 1) {
        return copy_private_page(pgdir, addr, page, perm);
    }
    // 最后一个引用直接恢复写权限。
    return page_insert(pgdir, page, addr, perm);
}

const struct page_copy_ops cow_ops = {
    .copy = cow_copy,
    .write_fault = cow_write_fault,
};

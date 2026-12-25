/* HOS adaptation of ico-pc's MIT-licensed fiber.c. Uses the same
 * minicoro AArch64 context switch with a guard page below each stack.
 * The allocator maps two heap slices with an unmapped storage page between.
 * The mapped heap source is never touched until svcUnmapMemory restores it. */
#include <switch.h>
#include <malloc.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MINICORO_IMPL
#define MCO_NO_DEFAULT_ALLOCATOR
#define MCO_NO_MULTITHREAD
#define MCO_USE_ASM
#include "minicoro.h"
#include "diag_host.h"
#include "fiber.h"

#define PAGE_SIZE 4096u
struct IcoFiber {
    mco_coro *co;
    void (*fn)(void *);
    void *arg;
    size_t stack_size, total, prefix, stack_offset;
    void *source, *mirror;
    VirtmemReservation *reservation;
};

static IcoFiber *slots[ICO_FIBER_POOL_SLOTS];

static void mapped_free(void *ptr, size_t size, void *opaque)
{
    IcoFiber *f = opaque;
    (void)ptr; (void)size;
    virtmemLock();
    Result stack_rc = svcUnmapMemory((char *)f->mirror + f->stack_offset,
        (char *)f->source + f->stack_offset, f->total - f->stack_offset);
    Result prefix_rc = svcUnmapMemory(f->mirror, f->source, f->prefix);
    if (R_SUCCEEDED(stack_rc) && R_SUCCEEDED(prefix_rc)) {
        virtmemRemoveReservation(f->reservation);
    }
    virtmemUnlock();
    if (R_FAILED(stack_rc) || R_FAILED(prefix_rc)) {
        ico_diag_set_failure("fiber: unmap failed: %08x / %08x", stack_rc, prefix_rc);
        /* Never return borrowed pages to malloc. */
        abort();
    }
    free(f->source);
    f->source = f->mirror = NULL;
    f->reservation = NULL;
}

static void *mapped_alloc(size_t size, void *opaque)
{
    IcoFiber *f = opaque;
    size_t header = size - f->stack_size - 16;
    size_t start = ((header + PAGE_SIZE - 1) & ~(size_t)(PAGE_SIZE - 1)) - header;
    f->total = (size + PAGE_SIZE + PAGE_SIZE - 1) & ~(size_t)(PAGE_SIZE - 1);
    f->stack_offset = start + header;
    f->prefix = f->stack_offset - PAGE_SIZE;
    f->source = memalign(PAGE_SIZE, f->total);
    if (f->source == NULL) { return NULL; }
    memset(f->source, 0, f->total);
    virtmemLock();
    f->mirror = virtmemFindStack(f->total, 4 * PAGE_SIZE);
    f->reservation = f->mirror ? virtmemAddReservation(f->mirror, f->total) : NULL;
    Result prefix_rc = MAKERESULT(Module_Libnx, LibnxError_OutOfMemory);
    Result stack_rc = prefix_rc;
    if (f->reservation != NULL) {
        prefix_rc = svcMapMemory(f->mirror, f->source, f->prefix);
        if (R_SUCCEEDED(prefix_rc)) {
            stack_rc = svcMapMemory((char *)f->mirror + f->stack_offset,
                (char *)f->source + f->stack_offset, f->total - f->stack_offset);
        }
    }
    if (R_FAILED(stack_rc)) {
        if (R_SUCCEEDED(prefix_rc)) {
            Result rc = svcUnmapMemory(f->mirror, f->source, f->prefix);
            if (R_FAILED(rc)) { virtmemUnlock(); abort(); }
        }
        if (f->reservation) { virtmemRemoveReservation(f->reservation); }
    }
    virtmemUnlock();
    if (R_FAILED(stack_rc)) {
        ico_diag_set_failure("fiber: guarded stack map failed: %08x / %08x", prefix_rc, stack_rc);
        free(f->source);
        f->source = f->mirror = NULL;
        f->reservation = NULL;
        return NULL;
    }
    MemoryInfo guard = {0};
    u32 page_info;
    Result rc = svcQueryMemory(&guard, &page_info, (u64)((char *)f->mirror + f->prefix));
    if (R_FAILED(rc) || guard.perm != Perm_None || guard.type != MemType_Unmapped) {
        ico_diag_set_failure("fiber: guard page validation failed: %08x", rc);
        mapped_free(NULL, 0, f);
        return NULL;
    }
    return (char *)f->mirror + start;
}

static void fiber_main(mco_coro *co)
{
    IcoFiber *f = mco_get_user_data(co);
    f->fn(f->arg);
}

static IcoFiber *create_fiber(void (*fn)(void *), void *arg, size_t stack_size)
{
    IcoFiber *f = calloc(1, sizeof(*f));
    if (f == NULL) { return NULL; }
    f->fn = fn; f->arg = arg;
    mco_desc desc = mco_desc_init(fiber_main, stack_size);
    desc.user_data = f;
    desc.coro_size += PAGE_SIZE - MCO_DEFAULT_STORAGE_SIZE;
    desc.storage_size = PAGE_SIZE;
    f->stack_size = desc.stack_size;
    desc.alloc_cb = mapped_alloc;
    desc.dealloc_cb = mapped_free;
    desc.allocator_data = f;
    mco_result rc = mco_create(&f->co, &desc);
    if (rc != MCO_SUCCESS) {
        ico_diag_set_failure("fiber: mco_create: %s", mco_result_description(rc));
        free(f);
        return NULL;
    }
    if (f->co->stack_base != (char *)f->mirror + f->stack_offset) {
        ico_diag_set_failure("fiber: minicoro stack does not follow the guard page");
        ico_fiber_destroy(f);
        return NULL;
    }
    return f;
}

int ico_fiber_resume(IcoFiber *f)
{
    return mco_resume(f->co) == MCO_SUCCESS ? 0 : -1;
}
void ico_fiber_yield(void)
{
    mco_coro *co = mco_running();
    mco_result rc = co ? mco_yield(co) : MCO_INVALID_COROUTINE;
    if (rc != MCO_SUCCESS) {
        ico_diag_set_failure("fiber: yield: %s", mco_result_description(rc));
        abort();
    }
}
void ico_fiber_destroy(IcoFiber *f)
{
    if (f == NULL) { return; }
    if (mco_destroy(f->co) != MCO_SUCCESS) { abort(); }
    for (int i = 0; i < ICO_FIBER_POOL_SLOTS; i++) {
        if (slots[i] == f) {
            slots[i] = NULL;
            break;
        }
    }
    free(f);
}
int ico_fiber_finished(IcoFiber *f) { return mco_status(f->co) == MCO_DEAD; }
IcoFiber *ico_fiber_current(void)
{
    mco_coro *co = mco_running();
    return co ? mco_get_user_data(co) : NULL;
}
const char *ico_fiber_backend(void) { return "HOS AArch64 asm"; }
int ico_fiber_has_guard_page(void) { return 1; }
int ico_fiber_current_stack(void **lo, void **hi)
{
    mco_coro *co = mco_running();
    if (co == NULL) { return -1; }
    *lo = co->stack_base;
    *hi = (char *)co->stack_base + co->stack_size;
    return 0;
}


/* Numbered scheduler slots, backed by individually guarded HOS stacks. */
IcoFiber *ico_fiber_create_in_slot(int slot, void (*fn)(void *), void *arg)
{
    if (slot < 0 || slot >= ICO_FIBER_POOL_SLOTS || slots[slot]) {
        return NULL;
    }
    slots[slot] = create_fiber(fn, arg, ICO_FIBER_STACK_SIZE);
    return slots[slot];
}

IcoFiber *ico_fiber_create(void (*fn)(void *), void *arg, size_t stack_size)
{
    if (stack_size > ICO_FIBER_STACK_SIZE) {
        return NULL;
    }
    for (int slot = ICO_FIBER_POOL_SLOTS - 1; slot >= 0; slot--) {
        if (!slots[slot]) {
            return ico_fiber_create_in_slot(slot, fn, arg);
        }
    }
    return NULL;
}

IcoFiber *ico_fiber_create_host(void (*fn)(void *), void *arg)
{
    return create_fiber(fn, arg, ICO_FIBER_HOST_STACK_SIZE);
}

IcoFiber *ico_fiber_in_slot(int slot)
{
    return slot >= 0 && slot < ICO_FIBER_POOL_SLOTS
        ? slots[slot] : NULL;
}

int ico_fiber_slot(const IcoFiber *f)
{
    if (f) {
        for (int i = 0; i < ICO_FIBER_POOL_SLOTS; i++) {
            if (slots[i] == f) {
                return i;
            }
        }
    }
    return -1;
}

int ico_fiber_slot_stack(int slot, uintptr_t *lo, uintptr_t *hi)
{
    IcoFiber *f = ico_fiber_in_slot(slot);
    if (!f || !lo || !hi) {
        return -1;
    }
    *lo = (uintptr_t)f->co->stack_base;
    *hi = *lo + f->co->stack_size;
    return 0;
}

void ico_fiber_slot_discard(int slot)
{
    ico_fiber_destroy(ico_fiber_in_slot(slot));
}

/* Switch fibers currently have individual mappings, not a contiguous
 * save-state pool. Report that limitation rather than fake its layout. */
int ico_fiber_pool_init_at(void *base)
{
    (void)base;
    return -1;
}

void *ico_fiber_pool_base(void) { return NULL; }
size_t ico_fiber_pool_slot_bytes(void) { return 0; }
int ico_fiber_pool_pinned(void) { return 0; }

/* Save-state serialization remains unsupported on this backend. */
int ico_fiber_slot_save(int slot, IcoFiberImage *out)
{
    (void)slot;
    (void)out;
    return -1;
}

int ico_fiber_slot_restore(int slot, const IcoFiberImage *in,
                           const IcoStateReloc *r)
{
    (void)slot;
    (void)in;
    (void)r;
    return -1;
}

uint64_t ico_fiber_image_sp(const IcoFiberImage *img)
{
    (void)img;
    return 0;
}

int ico_fiber_image_rewritten(const IcoFiberImage *img,
                              size_t *off, size_t *n)
{
    (void)img;
    (void)off;
    (void)n;
    return -1;
}

int ico_fiber_image_regs(const IcoFiberImage *img, size_t *off)
{
    (void)img;
    (void)off;
    return -1;
}

/* Windows-specific exception diagnostics. */
int ico_fiber_guard_hit(uintptr_t addr)
{
    (void)addr;
    return 0;
}

unsigned long ico_fiber_guard_limit_put_back(void)
{
    return 0;
}

int ico_fiber_guard_slot(uintptr_t addr)
{
    (void)addr;
    return -1;
}

int ico_fiber_walk(const void *context, uintptr_t *pcs, int max)
{
    (void)context;
    (void)pcs;
    (void)max;
    return 0;
}

int ico_stack_walk(const void *context, uintptr_t lo, uintptr_t hi,
                   uintptr_t *pcs, int max)
{
    (void)context;
    (void)lo;
    (void)hi;
    (void)pcs;
    (void)max;
    return 0;
}

int ico_fiber_fault_unhandled(const void *context)
{
    (void)context;
    return 0;
}

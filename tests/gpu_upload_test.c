#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "rd_internal.h"

#define MIB (UINT64_C(1) << 20)
RdContext g_rd;
static uint32_t slot, next_id = 100, creates, destroys, maps, old_id;
static uint64_t request;
static bool fail_map, mapped;
static uint8_t dummy_map;

uint32_t rd__ring_slot(void) { return slot; }
void rd__log(const char *fmt, ...) { (void)fmt; }
RhiBuffer rhi_create_buffer(const RhiBufferDesc *desc)
{
    request = desc->size;
    assert(desc->memory == RHI_MEM_UPLOAD);
    creates++;
    mapped = false;
    return (RhiBuffer){next_id++};
}
void *rhi_map_buffer(RhiBuffer buffer)
{
    assert(buffer.id >= 100);
    maps++;
    mapped = !fail_map;
    return mapped ? &dummy_map : NULL;
}
void rhi_destroy_buffer(RhiBuffer buffer)
{
    if (buffer.id == old_id) assert(mapped); /* Never discard old before new maps. */
    destroys++;
}

int main(void)
{
    memset(&g_rd, 0, sizeof(g_rd));
    for (slot=0; slot<RHI_FRAMES_IN_FLIGHT; slot++) {
        assert(rd__ensure_ring(34*MIB + 123));
        assert(request == 40*MIB && g_rd.ringCap[slot] == 40*MIB);
    }
    assert(RHI_FRAMES_IN_FLIGHT == 2);
    assert(g_rd.ringCap[0] + g_rd.ringCap[1] == 80*MIB); /* Previously 128 MiB. */
    slot = 0;
    uint32_t calls = creates;
    assert(rd__ensure_ring(33*MIB) && creates == calls);
    old_id = g_rd.ring[slot].id;
    assert(rd__ensure_ring(41*MIB));
    assert(request == 48*MIB && g_rd.ringCap[slot] == 48*MIB && destroys == 1);

    /* Keep the original tighter allocation fallback under memory pressure. */
    old_id = g_rd.ring[slot].id;
    g_rdRingFailOver = 50*MIB;
    assert(rd__ensure_ring(49*MIB + 123));
    assert(request == 50*MIB && g_rd.ringCap[slot] == 50*MIB);
    RhiBuffer kept = g_rd.ring[slot];
    uint8_t *kept_map = g_rd.ringMap[slot];
    calls = destroys;
    g_rdRingFailOver = MIB;
    assert(!rd__ensure_ring(70*MIB));
    assert(g_rd.ring[slot].id == kept.id && g_rd.ringCap[slot] == 50*MIB);
    assert(g_rd.ringMap[slot] == kept_map && destroys == calls);
    g_rdRingFailOver = 0;
    fail_map = true; old_id = kept.id;
    assert(!rd__ensure_ring(70*MIB + 123));
    assert(g_rd.ring[slot].id == kept.id && g_rd.ringMap[slot] == kept_map);
    assert(destroys == calls + 2); /* Two rejected new buffers, no old buffer. */
    fail_map = false;
    calls = creates;
    assert(!rd__ensure_ring(UINT64_MAX) && creates == calls);

    memset(&g_rd, 0, sizeof(g_rd)); old_id = 0;
    assert(rd__ensure_ring(4*MIB + 1) && request == 8*MIB);
    old_id = g_rd.ring[slot].id;
    assert(rd__ensure_ring(16*MIB + 1) && request == 32*MIB);
    assert(maps && creates);
    puts("PASS: actual upload buffers reserve 80 instead of 128 MiB for two 34 MiB estimates; reuse, map-before-retire, fallback, failure and overflow checks pass");
    return 0;
}

"""Avoid redundant Vulkan commands; keep barriers and resource lifetime intact."""
from pathlib import Path


def once(text, old, new):
    if text.count(old) != 1:
        raise SystemExit(f'Unexpected Vulkan state code: {old}')
    return text.replace(old, new, 1)


def adapt_state_cache(target: Path):
    header = target / 'vk/vk_internal.h'
    text = header.read_text()
    text = once(text, 'typedef struct VkrCmdList {', '''enum {
    VKR_CACHE_VIEWPORT = 1u, VKR_CACHE_SCISSOR = 2u, VKR_CACHE_INDEX = 4u,
    VKR_CACHE_STENCIL = 8u, VKR_CACHE_BLEND = 16u
};

typedef struct VkrCmdList {''')
    text = once(text, '    VkImage presentImage;', '''    VkImage presentImage;
    /* Dynamic state persists across passes. Frame recycling zeroes this
     * record, so every command buffer emits its first set, even for zeros. */
    uint32_t simpleValid, vertexValid;
    VkViewport lastViewport;
    VkRect2D lastScissor;
    VkBuffer lastVertex[RHI_MAX_VERTEX_ATTRS], lastIndex;
    VkDeviceSize lastVertexOffset[RHI_MAX_VERTEX_ATTRS], lastIndexOffset;
    VkIndexType lastIndexType;
    uint8_t lastStencil;
    float lastBlend[4];''')
    header.write_text(text)
    file = target / 'vk/vk_cmd.c'
    text = file.read_text()
    text = once(text, '    vkCmdSetViewport(c->cb, 0, 1, &vp);', '''    if (!(c->simpleValid & VKR_CACHE_VIEWPORT) ||
        memcmp(&c->lastViewport, &vp, sizeof(vp)) != 0) {
        vkCmdSetViewport(c->cb, 0, 1, &vp);
        c->lastViewport = vp;
        c->simpleValid |= VKR_CACHE_VIEWPORT;
    }''')
    text = once(text, '    vkCmdSetScissor(c->cb, 0, 1, &sc);', '''    if (!(c->simpleValid & VKR_CACHE_SCISSOR) ||
        memcmp(&c->lastScissor, &sc, sizeof(sc)) != 0) {
        vkCmdSetScissor(c->cb, 0, 1, &sc);
        c->lastScissor = sc;
        c->simpleValid |= VKR_CACHE_SCISSOR;
    }''')
    text = once(text, '    vkCmdBindVertexBuffers(c->cb, binding, 1, &buf->buffer, &off);', '''    const uint32_t bit = binding < RHI_MAX_VERTEX_ATTRS ? 1u << binding : 0;
    if (!bit || !(c->vertexValid & bit) || c->lastVertex[binding] != buf->buffer ||
        c->lastVertexOffset[binding] != off) {
        vkCmdBindVertexBuffers(c->cb, binding, 1, &buf->buffer, &off);
        if (bit) {
            c->lastVertex[binding] = buf->buffer;
            c->lastVertexOffset[binding] = off;
            c->vertexValid |= bit;
        }
    }''')
    text = once(text, '''    vkCmdBindIndexBuffer(c->cb, buf->buffer, offset,
                         u32 ? VK_INDEX_TYPE_UINT32 : VK_INDEX_TYPE_UINT16);''', '''    const VkIndexType type = u32 ? VK_INDEX_TYPE_UINT32 : VK_INDEX_TYPE_UINT16;
    if (!(c->simpleValid & VKR_CACHE_INDEX) || c->lastIndex != buf->buffer ||
        c->lastIndexOffset != offset || c->lastIndexType != type) {
        vkCmdBindIndexBuffer(c->cb, buf->buffer, offset, type);
        c->lastIndex = buf->buffer;
        c->lastIndexOffset = offset;
        c->lastIndexType = type;
        c->simpleValid |= VKR_CACHE_INDEX;
    }''')
    text = once(text, '        vkCmdSetStencilReference(c->cb, VK_STENCIL_FACE_FRONT_AND_BACK, ref);', '''        if (!(c->simpleValid & VKR_CACHE_STENCIL) || c->lastStencil != ref) {
            vkCmdSetStencilReference(c->cb, VK_STENCIL_FACE_FRONT_AND_BACK, ref);
            c->lastStencil = ref;
            c->simpleValid |= VKR_CACHE_STENCIL;
        }''')
    text = once(text, '        vkCmdSetBlendConstants(c->cb, rgba);', '''        if (!(c->simpleValid & VKR_CACHE_BLEND) ||
            memcmp(c->lastBlend, rgba, sizeof(c->lastBlend)) != 0) {
            vkCmdSetBlendConstants(c->cb, rgba);
            memcpy(c->lastBlend, rgba, sizeof(c->lastBlend));
            c->simpleValid |= VKR_CACHE_BLEND;
        }''')
    file.write_text(text)

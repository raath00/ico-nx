/* Real generated command setters, real RHI types, a recording Vulkan sink. */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "vk_internal.h"
#include "rhi_bind_cache.h"

VkrState g_vkr;
static VkrCmdList command;
static VkrBuffer buffers[2];
static unsigned vpCalls,scCalls,vbCalls,ibCalls,stCalls,blCalls,flushes;
static VkViewport viewport;
static VkRect2D scissor;
static VkBuffer vertex[16],indexBuffer;
static VkDeviceSize vertexOffset[16],indexOffset;
static VkIndexType indexType;
static uint8_t stencil;
static float blend[4];

VkrCmdList *vkr_get_cmd(RhiCommandList cl) { return cl.id==1?&command:NULL; }
VkrBuffer *vkr_get_buffer(RhiBuffer b) { return b.id>=1&&b.id<=2?&buffers[b.id-1]:NULL; }
void vkr_flush_barriers(VkrCmdList *c) { assert(c==&command);flushes++; }
VKAPI_ATTR void VKAPI_CALL vkCmdSetViewport(VkCommandBuffer c,uint32_t first,uint32_t n,const VkViewport *v)
{ (void)c;assert(first==0&&n==1);viewport=*v;vpCalls++; }
VKAPI_ATTR void VKAPI_CALL vkCmdSetScissor(VkCommandBuffer c,uint32_t first,uint32_t n,const VkRect2D *s)
{ (void)c;assert(first==0&&n==1);scissor=*s;scCalls++; }
VKAPI_ATTR void VKAPI_CALL vkCmdBindVertexBuffers(VkCommandBuffer c,uint32_t first,uint32_t n,const VkBuffer *b,const VkDeviceSize *o)
{ (void)c;assert(first<16&&n==1);vertex[first]=*b;vertexOffset[first]=*o;vbCalls++; }
VKAPI_ATTR void VKAPI_CALL vkCmdBindIndexBuffer(VkCommandBuffer c,VkBuffer b,VkDeviceSize o,VkIndexType type)
{ (void)c;indexBuffer=b;indexOffset=o;indexType=type;ibCalls++; }
VKAPI_ATTR void VKAPI_CALL vkCmdSetStencilReference(VkCommandBuffer c,VkStencilFaceFlags face,uint32_t ref)
{ (void)c;assert(face==VK_STENCIL_FACE_FRONT_AND_BACK);stencil=(uint8_t)ref;stCalls++; }
VKAPI_ATTR void VKAPI_CALL vkCmdSetBlendConstants(VkCommandBuffer c,const float value[4])
{ (void)c;memcpy(blend,value,sizeof(blend));blCalls++; }

static void same_sets(void)
{
    const RhiCommandList cl={1};
    const RhiViewport vp={0,0,960,540,0,1};
    const RhiRect sc={0,0,960,540};
    const float b[4]={0,0,0,0};
    rhi_cmd_set_viewport(cl,&vp);rhi_cmd_set_scissor(cl,&sc);
    rhi_cmd_set_vertex_buffer(cl,0,(RhiBuffer){1},0);
    rhi_cmd_set_index_buffer(cl,(RhiBuffer){1},0,false);
    rhi_cmd_set_stencil_ref(cl,0);rhi_cmd_set_blend_constant(cl,b);
}

int main(void)
{
    buffers[0].buffer=(VkBuffer)(uintptr_t)100;
    buffers[1].buffer=(VkBuffer)(uintptr_t)101;
    for(unsigned i=0;i<1000;i++)same_sets();

    if (!rhi_bind_cache_enabled()) {
        assert(vpCalls==1000&&scCalls==1000&&vbCalls==1000);
        assert(ibCalls==1000&&stCalls==1000&&blCalls==1000);
        assert(flushes==6000);
        assert(viewport.y==540&&viewport.height==-540);
        assert(viewport.maxDepth==1);
        assert(scissor.extent.width==960);
        assert(vertex[0]==buffers[0].buffer);
        assert(indexBuffer==buffers[0].buffer);
        assert(indexOffset==0&&stencil==0);
        assert(blend[0]==0&&blend[1]==0&&blend[2]==0&&blend[3]==0);
        puts("PASS: disabled binding cache emits all 6000 Vulkan commands");
        return 0;
    }

    assert(vpCalls==1&&scCalls==1&&vbCalls==1&&ibCalls==1&&stCalls==1&&blCalls==1);
    assert(flushes==6000); /* Preserve barrier processing even when a state set is redundant. */
    assert(viewport.y==540&&viewport.height==-540&&viewport.maxDepth==1);
    assert(scissor.extent.width==960&&vertex[0]==buffers[0].buffer&&indexBuffer==buffers[0].buffer);
    const RhiCommandList cl={1};
    command.inPass=true;command.areaW=800;command.areaH=400;
    RhiRect sc={10,20,960,540};rhi_cmd_set_scissor(cl,&sc);
    assert(scissor.offset.x==10&&scissor.extent.width==790&&scissor.extent.height==380);
    command.areaW=700;rhi_cmd_set_scissor(cl,&sc);
    assert(scissor.extent.width==690&&scCalls==3);
    rhi_cmd_set_vertex_buffer(cl,0,(RhiBuffer){1},32);
    rhi_cmd_set_vertex_buffer(cl,0,(RhiBuffer){2},32);
    rhi_cmd_set_vertex_buffer(cl,1,(RhiBuffer){1},0);
    assert(vbCalls==4&&vertex[0]==buffers[1].buffer&&vertexOffset[0]==32);
    rhi_cmd_set_index_buffer(cl,(RhiBuffer){1},16,false);
    rhi_cmd_set_index_buffer(cl,(RhiBuffer){1},16,true);
    rhi_cmd_set_index_buffer(cl,(RhiBuffer){2},16,true);
    assert(ibCalls==4&&indexBuffer==buffers[1].buffer&&indexOffset==16&&indexType==VK_INDEX_TYPE_UINT32);
    rhi_cmd_set_stencil_ref(cl,64);assert(stCalls==2&&stencil==64);
    float b[4]={0,0.5f,0,0};rhi_cmd_set_blend_constant(cl,b);
    assert(blCalls==2&&blend[1]==0.5f);
    RhiViewport vp={0,0,960,540,0.25f,0.75f};rhi_cmd_set_viewport(cl,&vp);
    assert(vpCalls==2&&viewport.minDepth==0.25f&&viewport.maxDepth==0.75f);
    /* Frame recycling clears the actual command struct, as vkr_recycle_frame does. */
    memset(&command,0,sizeof(command));
    same_sets();
    assert(vpCalls==3&&scCalls==4&&vbCalls==5&&ibCalls==5&&stCalls==3&&blCalls==3);
    puts("PASS: 6000 repeated RHI setters emit 6 Vulkan commands; changed state, clipped scissor, bindings, barriers and frame reset preserved");
    return 0;
}

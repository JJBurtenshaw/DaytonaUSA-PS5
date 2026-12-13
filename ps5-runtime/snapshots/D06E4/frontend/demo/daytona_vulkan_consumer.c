/* D05H3B: synchronous continuous session, derived from authenticated C2E. */
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include "triangle-shaders.h"
#include "model2-shaders.h"
#include "daytona_vulkan_consumer.h"
#include "daytona_display_policy.h"
extern unsigned daytona_output_requested,daytona_output_mask,daytona_output_active,daytona_linear_available,daytona_active_filter;
static unsigned output_slot(uint32_t w,uint32_t h,uint32_t refresh){
 if(refresh<59000 || refresh>61000)return 0;
 if(w==1920 && h==1080)return 1;
 if(w==2560 && h==1440)return 2;
 if(w==3840 && h==2160)return 3;
 return 0;
}
static int choose_output(const int *indices,unsigned requested){
 if(requested>=1 && requested<=3 && indices[requested]>=0)return indices[requested];
 for(int i=3;i>=1;--i)if(indices[i]>=0)return indices[i];
 return -1;
}

extern VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vk_icdGetInstanceProcAddr(VkInstance, const char *);
VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetInstanceProcAddr(VkInstance i, const char *n) {
    return vk_icdGetInstanceProcAddr(i,n);
}
static FILE *report;
/* Production session: bounded startup/terminal logs; no per-frame success I/O. */
static int quiet_frame, log_failed;
static void error_note(const char *fmt, ...) {
    va_list a; va_start(a,fmt); int n=vfprintf(report,fmt,a); va_end(a);
    if(n<0 || fputc('\n',report)==EOF || fflush(report)!=0)log_failed=1;
}
static void note(const char *fmt, ...) {
    if(quiet_frame)return;
    va_list a; va_start(a,fmt); int n=vfprintf(report,fmt,a); va_end(a);
    if(n<0 || fputc('\n',report)==EOF || fflush(report)!=0)log_failed=1;
}
#define DECL(n) static PFN_##n p_##n
DECL(vkCreateInstance); DECL(vkDestroyInstance); DECL(vkEnumeratePhysicalDevices);
DECL(vkGetPhysicalDeviceProperties); DECL(vkGetPhysicalDeviceQueueFamilyProperties);
DECL(vkGetPhysicalDeviceMemoryProperties); DECL(vkGetPhysicalDeviceFormatProperties);
DECL(vkCreateDevice); DECL(vkGetDeviceProcAddr); DECL(vkDestroyDevice);
DECL(vkGetDeviceQueue); DECL(vkCreateImage); DECL(vkDestroyImage);
DECL(vkGetImageMemoryRequirements); DECL(vkAllocateMemory); DECL(vkFreeMemory);
DECL(vkBindImageMemory); DECL(vkCreateBuffer); DECL(vkDestroyBuffer);
DECL(vkGetBufferMemoryRequirements); DECL(vkBindBufferMemory); DECL(vkCreateCommandPool);
DECL(vkDestroyCommandPool); DECL(vkAllocateCommandBuffers); DECL(vkBeginCommandBuffer);
DECL(vkCmdPipelineBarrier); DECL(vkCmdClearColorImage); DECL(vkCmdCopyImageToBuffer); DECL(vkCmdBlitImage);
DECL(vkEndCommandBuffer); DECL(vkCreateFence); DECL(vkDestroyFence); DECL(vkQueueSubmit);
DECL(vkWaitForFences); DECL(vkMapMemory); DECL(vkUnmapMemory); DECL(vkInvalidateMappedMemoryRanges);
DECL(vkCreateImageView);
DECL(vkDestroyImageView);
DECL(vkCreateRenderPass);
DECL(vkDestroyRenderPass);
DECL(vkCreateFramebuffer);
DECL(vkDestroyFramebuffer);
DECL(vkCreateShaderModule);
DECL(vkDestroyShaderModule);
DECL(vkCreatePipelineLayout);
DECL(vkDestroyPipelineLayout);
DECL(vkCreateGraphicsPipelines);
DECL(vkDestroyPipeline);
DECL(vkCmdBeginRenderPass);
DECL(vkCmdEndRenderPass);
DECL(vkCmdBindPipeline);
DECL(vkCmdDraw);
DECL(vkGetPhysicalDeviceDisplayPropertiesKHR);
DECL(vkGetDisplayModePropertiesKHR);
DECL(vkGetPhysicalDeviceDisplayPlanePropertiesKHR);
DECL(vkGetDisplayPlaneSupportedDisplaysKHR);
DECL(vkGetDisplayPlaneCapabilitiesKHR);
DECL(vkCreateDisplayPlaneSurfaceKHR);
DECL(vkDestroySurfaceKHR);
DECL(vkGetPhysicalDeviceSurfaceSupportKHR);
DECL(vkGetPhysicalDeviceSurfaceCapabilitiesKHR);
DECL(vkGetPhysicalDeviceSurfaceFormatsKHR);
DECL(vkGetPhysicalDeviceSurfacePresentModesKHR);
DECL(vkCreateSwapchainKHR);
DECL(vkDestroySwapchainKHR);
DECL(vkGetSwapchainImagesKHR);
DECL(vkAcquireNextImageKHR);
DECL(vkQueuePresentKHR);
DECL(vkCreateSemaphore);
DECL(vkDestroySemaphore);
DECL(vkResetCommandBuffer);
DECL(vkResetFences);
DECL(vkDeviceWaitIdle);
DECL(vkCreateSampler); DECL(vkDestroySampler); DECL(vkCreateDescriptorPool); DECL(vkDestroyDescriptorPool); DECL(vkAllocateDescriptorSets); DECL(vkUpdateDescriptorSets); DECL(vkCmdCopyBufferToImage); DECL(vkCmdSetViewport); DECL(vkCmdSetScissor); DECL(vkCmdBindDescriptorSets); DECL(vkCmdBindVertexBuffers);
#define LOAD_I(i,n) do { note("BEFORE ICD LOOKUP %s",#n); p_##n=(PFN_##n)vkGetInstanceProcAddr(i,#n); note("AFTER ICD LOOKUP %s present=%d",#n,p_##n!=NULL); if(!p_##n){note("MISSING %s",#n);goto done;} } while(0)
#define LOAD_D(n) do { note("BEFORE DEVICE LOOKUP %s",#n); p_##n=(PFN_##n)p_vkGetDeviceProcAddr(dev,#n); note("AFTER DEVICE LOOKUP %s present=%d",#n,p_##n!=NULL); if(!p_##n){note("MISSING %s",#n);goto done;} } while(0)
#define CHECK(expr) do { note("BEFORE CALL %s",#expr); VkResult r_=(expr); note("%s = %d",#expr,(int)r_); if(r_!=VK_SUCCESS){error_note("VULKAN_CALL_FAILED %s result=%d",#expr,(int)r_);goto done;} } while(0)
#define REQUIRE(expr) do { if(!(expr)){error_note("VULKAN_REQUIRE_FAILED %s",#expr);goto done;} } while(0)
/* Optional startup-only capability telemetry. No extension is enabled here. */
static void d06_log_instance_extensions(void) {
    PFN_vkEnumerateInstanceExtensionProperties f=(PFN_vkEnumerateInstanceExtensionProperties)vkGetInstanceProcAddr(VK_NULL_HANDLE,"vkEnumerateInstanceExtensionProperties");
    if(!f){note("INSTANCE_EXTENSIONS unavailable");return;}
    uint32_t n=0; VkResult r=f(NULL,&n,NULL); note("INSTANCE_EXTENSIONS count=%u result=%d",n,(int)r);
    if(r!=VK_SUCCESS || !n || n>512)return;
    uint32_t cap=n; VkExtensionProperties *p=calloc(cap,sizeof(*p)); if(!p){note("INSTANCE_EXTENSIONS allocation failed");return;}
    r=f(NULL,&n,p); note("INSTANCE_EXTENSIONS list_count=%u result=%d",n,(int)r);
    if((r==VK_SUCCESS || r==VK_INCOMPLETE) && n<=cap)for(uint32_t i=0;i<n;i++)note("INSTANCE_EXTENSION %.*s spec=%u",(int)sizeof(p[i].extensionName),p[i].extensionName,p[i].specVersion);
    free(p);
}
static void d06_log_device_extensions(VkInstance inst,VkPhysicalDevice phy) {
    PFN_vkEnumerateDeviceExtensionProperties f=(PFN_vkEnumerateDeviceExtensionProperties)vkGetInstanceProcAddr(inst,"vkEnumerateDeviceExtensionProperties");
    if(!f){note("DEVICE_EXTENSIONS unavailable");return;}
    uint32_t n=0; VkResult r=f(phy,NULL,&n,NULL); note("DEVICE_EXTENSIONS count=%u result=%d",n,(int)r);
    if(r!=VK_SUCCESS || !n || n>512)return;
    uint32_t cap=n; VkExtensionProperties *p=calloc(cap,sizeof(*p)); if(!p){note("DEVICE_EXTENSIONS allocation failed");return;}
    r=f(phy,NULL,&n,p); note("DEVICE_EXTENSIONS list_count=%u result=%d",n,(int)r);
    if((r==VK_SUCCESS || r==VK_INCOMPLETE) && n<=cap)for(uint32_t i=0;i<n;i++)note("DEVICE_EXTENSION %.*s spec=%u",(int)sizeof(p[i].extensionName),p[i].extensionName,p[i].specVersion);
    free(p);
}
static uint32_t memtype(const VkPhysicalDeviceMemoryProperties *m,uint32_t bits,VkMemoryPropertyFlags required,VkMemoryPropertyFlags preferred) {
    for(int pass=0;pass<2;pass++)for(uint32_t i=0;i<m->memoryTypeCount;i++) {
        VkMemoryPropertyFlags f=m->memoryTypes[i].propertyFlags;
        if((bits&(1u<<i)) && (f&required)==required && (pass || (f&preferred)==preferred))return i;
    }
    return UINT32_MAX;
}
/* Synthetic Model 2 quad: original shaders, native resolution, no ROM. */
#define QUAD_W 496u
#define QUAD_H 384u
#define QUAD_BYTES (QUAD_W*QUAD_H*4u)
/* Fixed 5x widescreen experiment; menu remains native. */
#define GAME_SCALE 5u
#define LOGICAL_W 662u
#define GAME_W (LOGICAL_W*GAME_SCALE)
#define GAME_H (QUAD_H*GAME_SCALE)
#define GAME_BYTES (GAME_W*GAME_H*4u)
typedef struct { VkBuffer buf; VkDeviceMemory mem; } QuadBuffer;
typedef struct { VkImage image; VkDeviceMemory mem; VkImageView view; } QuadImage;
static int quad_buffer(VkDevice dev,const VkPhysicalDeviceMemoryProperties *mp,QuadBuffer *b,VkDeviceSize size,VkBufferUsageFlags usage,const void *src) {
    int rc=1; void *map=NULL;
    VkBufferCreateInfo bi={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.size=size,.usage=usage,.sharingMode=VK_SHARING_MODE_EXCLUSIVE};
    CHECK(p_vkCreateBuffer(dev,&bi,NULL,&b->buf));
    VkMemoryRequirements req; p_vkGetBufferMemoryRequirements(dev,b->buf,&req);
    uint32_t mt=memtype(mp,req.memoryTypeBits,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,0); REQUIRE(mt!=UINT32_MAX);
    VkMemoryAllocateInfo ai={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=req.size,.memoryTypeIndex=mt};
    CHECK(p_vkAllocateMemory(dev,&ai,NULL,&b->mem)); CHECK(p_vkBindBufferMemory(dev,b->buf,b->mem,0));
    if(src){CHECK(p_vkMapMemory(dev,b->mem,0,size,0,&map)); REQUIRE(map); memcpy(map,src,(size_t)size);}
    rc=0;
done:
    if(map)p_vkUnmapMemory(dev,b->mem);
    return rc;
}
static int quad_image(VkDevice dev,const VkPhysicalDeviceMemoryProperties *mp,QuadImage *im,uint32_t w,uint32_t h,VkFormat fmt,VkImageUsageFlags usage,VkImageAspectFlags aspect) {
    int rc=1;
    VkImageCreateInfo ii={.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,.imageType=VK_IMAGE_TYPE_2D,.format=fmt,.extent={w,h,1},.mipLevels=1,.arrayLayers=1,.samples=VK_SAMPLE_COUNT_1_BIT,.tiling=VK_IMAGE_TILING_OPTIMAL,.usage=usage,.sharingMode=VK_SHARING_MODE_EXCLUSIVE,.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED};
    CHECK(p_vkCreateImage(dev,&ii,NULL,&im->image));
    VkMemoryRequirements req; p_vkGetImageMemoryRequirements(dev,im->image,&req);
    uint32_t mt=memtype(mp,req.memoryTypeBits,0,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT); REQUIRE(mt!=UINT32_MAX);
    VkMemoryAllocateInfo ai={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=req.size,.memoryTypeIndex=mt};
    CHECK(p_vkAllocateMemory(dev,&ai,NULL,&im->mem)); CHECK(p_vkBindImageMemory(dev,im->image,im->mem,0));
    VkImageViewCreateInfo vi={.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,.image=im->image,.viewType=VK_IMAGE_VIEW_TYPE_2D,.format=fmt,.subresourceRange={aspect,0,1,0,1}};
    CHECK(p_vkCreateImageView(dev,&vi,NULL,&im->view)); rc=0;
done: return rc;
}
static uint64_t phase_tick(void) {
    struct timespec ts={0};
    if(clock_gettime(CLOCK_MONOTONIC,&ts)!=0 || ts.tv_sec<0 || ts.tv_nsec<0 || ts.tv_nsec>=1000000000L)return 0;
    return (uint64_t)ts.tv_sec*UINT64_C(1000000000)+(uint64_t)ts.tv_nsec;
}
static int phase_valid(const uint64_t *t,unsigned n) {
    for(unsigned i=0;i<n;i++)if(!t[i] || (i && t[i]<t[i-1]))return 0;
    return 1;
}

/* One serially reused resource set, only for the bounded live-frame experiment. */
typedef struct {
    QuadImage color,depth;
    QuadBuffer vb,poly,ubo,tex,luma,xlat,pixels,data,readback;
    VkDescriptorPool dp; VkDescriptorSet desc[3]; VkFramebuffer fb;
    VkCommandPool pool; VkCommandBuffer cmd; VkFence fence;
    int ready;
    uint32_t logical_w, scale;
} PersistentFrame;
static int persistent_upload(VkDevice dev,QuadBuffer *b,VkDeviceSize size,const void *src) {
    int rc=1; void *map=NULL;
    CHECK(p_vkMapMemory(dev,b->mem,0,size,0,&map)); REQUIRE(map);
    memcpy(map,src,(size_t)size); rc=0;
done:
    if(map)p_vkUnmapMemory(dev,b->mem);
    return rc;
}
static void persistent_destroy(VkDevice dev,PersistentFrame *c) {
    if(c->fence)p_vkDestroyFence(dev,c->fence,NULL);
    if(c->pool)p_vkDestroyCommandPool(dev,c->pool,NULL);
    if(c->fb)p_vkDestroyFramebuffer(dev,c->fb,NULL);
    if(c->dp)p_vkDestroyDescriptorPool(dev,c->dp,NULL);
    QuadBuffer *buffers[]={&c->vb,&c->poly,&c->ubo,&c->tex,&c->luma,&c->xlat,&c->pixels,&c->data,&c->readback};
    for(unsigned i=0;i<9;i++){if(buffers[i]->buf)p_vkDestroyBuffer(dev,buffers[i]->buf,NULL);if(buffers[i]->mem)p_vkFreeMemory(dev,buffers[i]->mem,NULL);}
    QuadImage *images[]={&c->color,&c->depth};
    for(unsigned i=0;i<2;i++){if(images[i]->view)p_vkDestroyImageView(dev,images[i]->view,NULL);if(images[i]->image)p_vkDestroyImage(dev,images[i]->image,NULL);if(images[i]->mem)p_vkFreeMemory(dev,images[i]->mem,NULL);}
    memset(c,0,sizeof *c);note("LIVE PERSISTENT DESTROYED");
}
static int model2_persistent_frame(VkDevice dev,VkQueue queue,uint32_t qfamily,const VkPhysicalDeviceMemoryProperties *mp,VkRenderPass pass,const VkPipeline *pipes,const VkPipelineLayout *layouts,const VkDescriptorSetLayout *sets,int *in_flight,const RealPin *pin,const uint8_t *raw,size_t raw_size, PersistentFrame *cache,DaytonaVulkanStats *stats) {
    const uint32_t game_h=QUAD_H*cache->scale;
    const uint32_t logical_w=cache->logical_w, game_w=logical_w*cache->scale, game_bytes=game_w*game_h*4u;
    uint64_t phase[10]={phase_tick()};
    int rc=1;void *mapped=NULL;RealView v={0};
    QuadImage color=cache->color,depth=cache->depth;QuadBuffer vb=cache->vb,poly=cache->poly,ubo=cache->ubo,tex=cache->tex,luma=cache->luma,xlat=cache->xlat,pixels=cache->pixels,data=cache->data,readback=cache->readback;
    VkDescriptorPool dp=cache->dp;VkDescriptorSet desc[3];memcpy(desc,cache->desc,sizeof desc);VkFramebuffer fb=cache->fb;VkCommandPool pool=cache->pool;VkCommandBuffer cmd=cache->cmd;VkFence fence=cache->fence;
    REQUIRE(raw && pin && !*in_flight && pin->frame>0);
    REQUIRE(raw_size<=128u*1024u*1024u && raw_size==pin->size);
    const int sample=(pin->frame==1 || pin->frame%60u==0);
    int parsed=real_parse_live_extent(raw,raw_size,pin,&v,logical_w);
    REQUIRE(parsed==0);
    REQUIRE(v.nv<=65536u);
    phase[1]=phase_tick();
    if(!cache->ready){
    REQUIRE(quad_image(dev,mp,&color,game_w,game_h,VK_FORMAT_B8G8R8A8_UNORM,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT,VK_IMAGE_ASPECT_COLOR_BIT)==0);
    REQUIRE(quad_image(dev,mp,&depth,game_w,game_h,VK_FORMAT_D16_UNORM,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,VK_IMAGE_ASPECT_DEPTH_BIT)==0);
    REQUIRE(quad_buffer(dev,mp,&vb,96,VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,NULL)==0);
    REQUIRE(quad_buffer(dev,mp,&poly,65536u*64u,VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,NULL)==0);
    REQUIRE(quad_buffer(dev,mp,&ubo,16,VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,NULL)==0);
    REQUIRE(quad_buffer(dev,mp,&tex,4194304,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,NULL)==0);
    REQUIRE(quad_buffer(dev,mp,&luma,131072,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,NULL)==0);
    REQUIRE(quad_buffer(dev,mp,&xlat,98304,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,NULL)==0);
    REQUIRE(quad_buffer(dev,mp,&pixels,2097152,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,NULL)==0);
    REQUIRE(quad_buffer(dev,mp,&data,41024,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,NULL)==0);
    REQUIRE(quad_buffer(dev,mp,&readback,game_bytes,VK_BUFFER_USAGE_TRANSFER_DST_BIT,NULL)==0);
    VkDescriptorPoolSize sizes[]={{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1},{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,5}};
    VkDescriptorPoolCreateInfo dpi={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=3,.poolSizeCount=2,.pPoolSizes=sizes};CHECK(p_vkCreateDescriptorPool(dev,&dpi,NULL,&dp));
    VkDescriptorSetLayout order[]={sets[1],sets[2],sets[4]};VkDescriptorSetAllocateInfo dai={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=dp,.descriptorSetCount=3,.pSetLayouts=order};CHECK(p_vkAllocateDescriptorSets(dev,&dai,desc));
    VkDescriptorBufferInfo db[]={{ubo.buf,0,16},{tex.buf,0,4194304},{luma.buf,0,131072},{xlat.buf,0,98304},{pixels.buf,0,2097152},{data.buf,0,41024}};
    VkWriteDescriptorSet writes[6]={0};for(unsigned i=0;i<6;i++)writes[i]=(VkWriteDescriptorSet){.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=desc[i==0?0:i<4?1:2],.dstBinding=i==0?0:i<4?i-1:i-4,.descriptorCount=1,.descriptorType=i?VK_DESCRIPTOR_TYPE_STORAGE_BUFFER:VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,.pBufferInfo=&db[i]};
    p_vkUpdateDescriptorSets(dev,6,writes,0,NULL);
    VkImageView views[]={color.view,depth.view};VkFramebufferCreateInfo fbi={.sType=VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,.renderPass=pass,.attachmentCount=2,.pAttachments=views,.width=game_w,.height=game_h,.layers=1};CHECK(p_vkCreateFramebuffer(dev,&fbi,NULL,&fb));
    VkCommandPoolCreateInfo pi={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,.queueFamilyIndex=qfamily};CHECK(p_vkCreateCommandPool(dev,&pi,NULL,&pool));
    VkCommandBufferAllocateInfo cai={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,.commandPool=pool,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=1};CHECK(p_vkAllocateCommandBuffers(dev,&cai,&cmd));
    VkFenceCreateInfo fi={.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};CHECK(p_vkCreateFence(dev,&fi,NULL,&fence));
    cache->ready=1;note("LIVE PERSISTENT CREATED buffers=9 images=2 vertex_capacity=65536");
    }else{
        CHECK(p_vkResetCommandBuffer(cmd,0));CHECK(p_vkResetFences(dev,1,&fence));
        note("LIVE PERSISTENT REUSE frame=%u",pin->frame);
    }
    phase[2]=phase_tick();
    REQUIRE(persistent_upload(dev,&vb,96,v.quad)==0);
    if(v.nv) REQUIRE(persistent_upload(dev,&poly,(VkDeviceSize)v.nv*64,v.vertices)==0);
    REQUIRE(persistent_upload(dev,&ubo,16,v.screen)==0);
    REQUIRE(persistent_upload(dev,&tex,4194304,v.tex)==0);
    REQUIRE(persistent_upload(dev,&luma,131072,v.luma)==0);
    REQUIRE(persistent_upload(dev,&xlat,98304,v.xlat)==0);
    REQUIRE(persistent_upload(dev,&pixels,2097152,v.tilepix)==0);
    REQUIRE(persistent_upload(dev,&data,41024,v.tiledata)==0);
    phase[3]=phase_tick();
    VkCommandBufferBeginInfo cbi={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};CHECK(p_vkBeginCommandBuffer(cmd,&cbi));
    VkClearValue clears[2]={{.color.float32={0,0,0,1}},{.depthStencil={1,0}}};
    VkRenderPassBeginInfo rbi={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,.renderPass=pass,.framebuffer=fb,.renderArea={{0,0},{game_w,game_h}},.clearValueCount=2,.pClearValues=clears};
    p_vkCmdBeginRenderPass(cmd,&rbi,VK_SUBPASS_CONTENTS_INLINE);
    VkViewport viewport={0,game_h,game_w,-(float)game_h,0,1};VkRect2D scissor={{0,0},{game_w,game_h}};
    p_vkCmdSetViewport(cmd,0,1,&viewport);p_vkCmdSetScissor(cmd,0,1,&scissor);
    VkDescriptorSet tile_desc[]={desc[0],desc[2]},poly_desc[]={desc[0],desc[1]};VkDeviceSize off=0;
    p_vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,pipes[2]);p_vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,layouts[2],1,2,tile_desc,0,NULL);p_vkCmdBindVertexBuffers(cmd,0,1,&vb.buf,&off);p_vkCmdDraw(cmd,6,1,0,0);
    note("REAL FRAME BACKGROUND frame=%u",pin->frame);
    if(v.nv){
        p_vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,pipes[0]);p_vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,layouts[0],1,2,poly_desc,0,NULL);p_vkCmdBindVertexBuffers(cmd,0,1,&poly.buf,&off);
        for(uint32_t i=0;i<v.nb;i++){const uint8_t *b=v.batches+(size_t)i*24;VkRect2D clip={{(int32_t)real_u32(b+8),(int32_t)real_u32(b+12)},{real_u32(b+16),real_u32(b+20)}};REQUIRE(clip.offset.x>=0 && clip.offset.y>=0 && (uint32_t)clip.offset.x<=logical_w && (uint32_t)clip.offset.y<=QUAD_H && clip.extent.width<=logical_w-(uint32_t)clip.offset.x && clip.extent.height<=QUAD_H-(uint32_t)clip.offset.y);clip.offset.x*=(int32_t)cache->scale;clip.offset.y*=(int32_t)cache->scale;clip.extent.width*=cache->scale;clip.extent.height*=cache->scale;p_vkCmdSetScissor(cmd,0,1,&clip);p_vkCmdDraw(cmd,real_u32(b+4),1,real_u32(b),0);}
    }
    note("REAL FRAME POLYGONS frame=%u vertices=%u batches=%u",pin->frame,v.nv,v.nb);
    p_vkCmdSetScissor(cmd,0,1,&scissor);p_vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,pipes[3]);p_vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,layouts[2],1,2,tile_desc,0,NULL);p_vkCmdBindVertexBuffers(cmd,0,1,&vb.buf,&off);p_vkCmdDraw(cmd,6,1,0,0);
    note("REAL FRAME FOREGROUND frame=%u",pin->frame);
    p_vkCmdEndRenderPass(cmd);
    VkImageMemoryBarrier barrier={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT,.oldLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.image=color.image,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
    p_vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,0,NULL,1,&barrier);
    if(sample){
    VkBufferImageCopy copy={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={game_w,game_h,1}};p_vkCmdCopyImageToBuffer(cmd,color.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,readback.buf,1,&copy);
    VkBufferMemoryBarrier bb={.sType=VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.buffer=readback.buf,.size=VK_WHOLE_SIZE};
    p_vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,0,NULL,1,&bb,0,NULL);
    }
    CHECK(p_vkEndCommandBuffer(cmd));
    phase[4]=phase_tick();
    VkSubmitInfo si={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&cmd};*in_flight=1;CHECK(p_vkQueueSubmit(queue,1,&si,fence));phase[5]=phase_tick();CHECK(p_vkWaitForFences(dev,1,&fence,VK_TRUE,UINT64_C(10000000000)));*in_flight=0;phase[6]=phase_tick();
    if(sample){
        CHECK(p_vkMapMemory(dev,readback.mem,0,game_bytes,0,&mapped));REQUIRE(mapped);
        const uint8_t *actual=mapped;uint64_t fnv=real_fnv(actual,game_bytes);uint32_t nonblack=0;
        for(uint32_t i=0;i<game_w*game_h;i++)if(real_u32(actual+4*i)&0xffffffu)nonblack++;
        stats->last_gpu_fnv=fnv;stats->last_nonblack=nonblack;stats->last_readback_frame=pin->frame;
    }
    phase[7]=phase_tick();
    if(sample)error_note("D06F4K SAMPLE EXTENT frame=%u width=%u height=%u",pin->frame,game_w,game_h);
    if(sample)error_note("D06F4I FINGERPRINT frame=%u hash=%016llx nonblack=%u final=0",pin->frame,(unsigned long long)stats->last_gpu_fnv,stats->last_nonblack);
    phase[8]=phase_tick();rc=0;
done:
    cache->color=color;cache->depth=depth;cache->vb=vb;cache->poly=poly;cache->ubo=ubo;cache->tex=tex;cache->luma=luma;cache->xlat=xlat;cache->pixels=pixels;cache->data=data;cache->readback=readback;
    cache->dp=dp;memcpy(cache->desc,desc,sizeof desc);cache->fb=fb;cache->pool=pool;cache->cmd=cmd;cache->fence=fence;
    if(*in_flight){note("FAIL_REAL_FRAME_GPU_WORK_MAY_BE_IN_FLIGHT");return rc;}
    if(mapped)p_vkUnmapMemory(dev,readback.mem);
    phase[9]=phase_tick();
    if(!rc){
        if(!phase_valid(phase,10)){note("LIVE PHASE CLOCK FAILED frame=%u",pin->frame);rc=1;}
        else ((pin->frame==1 || pin->frame%120u==0 || pin->frame%120u==1)?error_note:note)("LIVE PHASE GPU frame=%u parse_ns=%llu setup_ns=%llu upload_ns=%llu record_ns=%llu submit_ns=%llu fence_ns=%llu readback_ns=%llu verify_save_ns=%llu cleanup_ns=%llu",pin->frame,
            (unsigned long long)(phase[1]-phase[0]),(unsigned long long)(phase[2]-phase[1]),(unsigned long long)(phase[3]-phase[2]),(unsigned long long)(phase[4]-phase[3]),(unsigned long long)(phase[5]-phase[4]),(unsigned long long)(phase[6]-phase[5]),(unsigned long long)(phase[7]-phase[6]),(unsigned long long)(phase[8]-phase[7]),(unsigned long long)(phase[9]-phase[8]));
    }
    note("REAL FRAME END frame=%u %s",pin->frame,rc?"FAIL":"PASS");return rc;
}


/* Serial display transfer, separate from the qualified offscreen render.
 * Reacquisition proves that the per-image present semaphore can be reused.
 * The submit fence protects the source image, acquired semaphore and command buffer. */
typedef struct {
    VkSwapchainKHR swap; const VkImage *images; const VkSemaphore *rendered;
    VkSemaphore acquired; VkCommandBuffer cmd; VkFence fence;
    VkExtent2D extent; uint32_t count,seen,completed,menu_completed;
} LiveDisplay;
static int display_live_frame(VkDevice dev,VkQueue queue,LiveDisplay *d,VkImage source,uint32_t frame,int *in_flight,unsigned mode,int menu,QuadBuffer *upload,uint32_t source_w,uint32_t source_h,unsigned linear) {
    uint64_t phase[6]={phase_tick()};
    int rc=1; uint32_t ix=UINT32_MAX;
    REQUIRE(!linear || (!menu && daytona_linear_available));
    REQUIRE(d && source && !*in_flight && (menu ? (d->menu_completed<UINT32_MAX && frame==d->completed && upload && upload->buf) : (d->completed<UINT32_MAX && frame==1u+d->completed && !upload)));
    *in_flight=1; note(menu?"MENU DISPLAY ACQUIRE after_frame=%u":"LIVE DISPLAY ACQUIRE frame=%u",frame);
    CHECK(p_vkAcquireNextImageKHR(dev,d->swap,UINT64_C(5000000000),d->acquired,VK_NULL_HANDLE,&ix)); REQUIRE(ix<d->count);phase[1]=phase_tick();
    CHECK(p_vkResetCommandBuffer(d->cmd,0));
    VkCommandBufferBeginInfo bi={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    CHECK(p_vkBeginCommandBuffer(d->cmd,&bi));
    if(menu){
        VkImageMemoryBarrier mb={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.srcAccessMask=0,.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.oldLayout=VK_IMAGE_LAYOUT_UNDEFINED,.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.image=source,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
        p_vkCmdPipelineBarrier(d->cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,0,NULL,1,&mb);
        VkBufferImageCopy mc={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={QUAD_W,QUAD_H,1}};
        p_vkCmdCopyBufferToImage(d->cmd,upload->buf,source,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&mc);
        mb.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;mb.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;mb.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;mb.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        p_vkCmdPipelineBarrier(d->cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,0,NULL,1,&mb);
    }
    VkImageMemoryBarrier b={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.srcAccessMask=0,.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.oldLayout=VK_IMAGE_LAYOUT_UNDEFINED,.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.image=d->images[ix],.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
    p_vkCmdPipelineBarrier(d->cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,0,NULL,1,&b);
    VkClearColorValue black={.float32={0,0,0,1}};
    p_vkCmdClearColorImage(d->cmd,b.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,&black,1,&b.subresourceRange);
    b.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;b.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    p_vkCmdPipelineBarrier(d->cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,0,NULL,1,&b);
    /* Original arcade presentation is 4:3, not the 496:384 pixel ratio. */
    D06Rect rect;REQUIRE(d06_rect(d->extent.width,d->extent.height,mode,&rect));
    uint32_t w=rect.w,h=rect.h;int32_t x=(int32_t)rect.x,y=(int32_t)rect.y;
    VkImageBlit blit={.srcSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.srcOffsets={{0,0,0},{source_w,source_h,1}},.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.dstOffsets={{x,y,0},{x+(int32_t)w,y+(int32_t)h,1}}};
    p_vkCmdBlitImage(d->cmd,source,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,b.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&blit,linear?VK_FILTER_LINEAR:VK_FILTER_NEAREST);
    b.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;b.dstAccessMask=0;b.newLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    p_vkCmdPipelineBarrier(d->cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,0,0,NULL,0,NULL,1,&b);
    CHECK(p_vkEndCommandBuffer(d->cmd));CHECK(p_vkResetFences(dev,1,&d->fence));phase[2]=phase_tick();
    VkPipelineStageFlags wait=VK_PIPELINE_STAGE_TRANSFER_BIT;
    VkSubmitInfo si={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.waitSemaphoreCount=1,.pWaitSemaphores=&d->acquired,.pWaitDstStageMask=&wait,.commandBufferCount=1,.pCommandBuffers=&d->cmd,.signalSemaphoreCount=1,.pSignalSemaphores=&d->rendered[ix]};
    CHECK(p_vkQueueSubmit(queue,1,&si,d->fence));phase[3]=phase_tick();
    VkPresentInfoKHR pi={.sType=VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,.waitSemaphoreCount=1,.pWaitSemaphores=&d->rendered[ix],.swapchainCount=1,.pSwapchains=&d->swap,.pImageIndices=&ix};
    CHECK(p_vkQueuePresentKHR(queue,&pi));phase[4]=phase_tick();
    CHECK(p_vkWaitForFences(dev,1,&d->fence,VK_TRUE,UINT64_C(5000000000)));
    *in_flight=0;phase[5]=phase_tick();
    REQUIRE(phase_valid(phase,6));
    ((!menu && (frame==1 || frame%120u==0 || frame%120u==1))?error_note:note)(menu?"MENU PHASE DISPLAY after_frame=%u acquire_ns=%llu record_ns=%llu submit_ns=%llu present_ns=%llu fence_ns=%llu":"LIVE PHASE DISPLAY frame=%u acquire_ns=%llu record_ns=%llu submit_ns=%llu present_ns=%llu fence_ns=%llu",frame,
        (unsigned long long)(phase[1]-phase[0]),(unsigned long long)(phase[2]-phase[1]),(unsigned long long)(phase[3]-phase[2]),(unsigned long long)(phase[4]-phase[3]),(unsigned long long)(phase[5]-phase[4]));
    if(menu){d->menu_completed++;note("MENU DISPLAY PRESENT after_frame=%u image=%u count=%u",frame,ix,d->menu_completed);}
    else {d->completed++;d->seen|=1u<<ix;note("LIVE DISPLAY PRESENT frame=%u image=%u rect=%d,%d,%u,%u",frame,ix,x,y,w,h);}rc=0;
done:
    if(rc)note("LIVE DISPLAY FAILED frame=%u",frame);
    return rc;
}
struct LiveRenderContext {
 VkDevice dev; VkQueue queue; uint32_t qfamily;
 const VkPhysicalDeviceMemoryProperties *mp; VkRenderPass pass;
 const VkPipeline *pipes; const VkPipelineLayout *layouts;
 const VkDescriptorSetLayout *sets; int *in_flight; uint32_t completed; PersistentFrame cache; LiveDisplay *display;
 DaytonaVulkanStats *stats; int failed; unsigned last_requested_filter; QuadImage menu_image; QuadBuffer menu_upload;
};
/* Borrowed immutable bytes, valid only until this synchronous call returns. */
static int render_live_callback(void *opaque,const RealPin *pin,const uint8_t *raw,size_t raw_size,unsigned mode) {
 struct LiveRenderContext *ctx=opaque;
 if(!ctx || ctx->failed)return 1;
 if(!raw || !pin || ctx->completed==UINT32_MAX || pin->frame!=1u+ctx->completed || raw_size!=pin->size || (mode&255u)>2u || ((mode>>8)&255u)<1u || ((mode>>8)&255u)>5u || (mode>>17)!=0u){ctx->failed=1;error_note("SESSION_SEQUENCE_OR_PACKET_FAILED");return 1;}
 if(raw_size<48u || *ctx->in_flight){ctx->failed=1;error_note("DISPLAY WIDTH TRANSITION UNSAFE");return 1;}
 const uint32_t width=real_u32(raw+8), scale=(mode>>8)&255u;const unsigned requested_filter=(mode>>16)&1u, linear=requested_filter&&daytona_linear_available;mode&=255u;
 if(width!=496u && width!=662u){ctx->failed=1;error_note("DISPLAY WIDTH INVALID");return 1;}
 if(width==662u && mode!=2u){ctx->failed=1;error_note("WIDE PRESENTATION MODE INVALID");return 1;}
 if(ctx->cache.logical_w!=width || ctx->cache.scale!=scale){
  const uint32_t old=ctx->cache.logical_w, old_scale=ctx->cache.scale;
  /* Previous offscreen and source-image transfer fences have completed synchronously. */
  if(ctx->cache.ready)persistent_destroy(ctx->dev,&ctx->cache);
  ctx->cache.logical_w=width;ctx->cache.scale=scale;
  error_note("D06F4N SCALE CHANGE frame=%u old=%u new=%u width=%u",pin->frame,old_scale,scale,width);
  error_note("D06F4K WIDTH CHANGE frame=%u old=%u new=%u",pin->frame,old,width);
 }
 quiet_frame=1;
 int rc=model2_persistent_frame(ctx->dev,ctx->queue,ctx->qfamily,ctx->mp,ctx->pass,ctx->pipes+(scale-1u)*4u,ctx->layouts,ctx->sets,ctx->in_flight,pin,raw,raw_size,&ctx->cache,ctx->stats);
 if(rc==0)rc=display_live_frame(ctx->dev,ctx->queue,ctx->display,ctx->cache.color.image,pin->frame,ctx->in_flight,mode,0,NULL,width*scale,QUAD_H*scale,linear);
 quiet_frame=0;
 if(rc==0){if(!ctx->completed || ctx->last_requested_filter!=requested_filter || daytona_active_filter!=linear)error_note("D06F4Q FILTER frame=%u requested=%u effective=%u available=%u",pin->frame,requested_filter,linear,daytona_linear_available);ctx->last_requested_filter=requested_filter;daytona_active_filter=linear;ctx->completed++;ctx->stats->presented=ctx->completed;ctx->stats->image_mask=ctx->display->seen;}
 else {ctx->failed=1;error_note("SESSION_FRAME_FAILED frame=%u gpu_uncertain=%d",pin->frame,*ctx->in_flight);}
 return rc;
}

/* Lazy display-only resources. No offscreen rendering or fingerprint mutation. */
static int menu_live_callback(void *opaque,const uint32_t *pixels,size_t count){
 struct LiveRenderContext *ctx=opaque;
 if(!ctx || ctx->failed)return 1;
 int rc=1;
 if(!pixels || count!=QUAD_W*QUAD_H || !ctx->completed || *ctx->in_flight)goto done;
 if(!ctx->menu_image.image){
    if(quad_image(ctx->dev,ctx->mp,&ctx->menu_image,QUAD_W,QUAD_H,VK_FORMAT_B8G8R8A8_UNORM,VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,VK_IMAGE_ASPECT_COLOR_BIT))goto done;
    if(quad_buffer(ctx->dev,ctx->mp,&ctx->menu_upload,QUAD_BYTES,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,NULL))goto done;
 }
 if(persistent_upload(ctx->dev,&ctx->menu_upload,QUAD_BYTES,pixels))goto done;
 rc=display_live_frame(ctx->dev,ctx->queue,ctx->display,ctx->menu_image.image,ctx->completed,ctx->in_flight,0,1,&ctx->menu_upload,QUAD_W,QUAD_H,0);
 if(!rc)ctx->stats->menu_presented=ctx->display->menu_completed;
 done:if(rc){ctx->failed=1;error_note("MENU DISPLAY FAILED");}return rc;
}

/* All four original pipelines; qualified draws plus tilemap cases. */
/* Final diagnostic sample, after the session and device idle. The game image is
 * separate from the menu image and remains in TRANSFER_SRC_OPTIMAL. No present
 * or engine advance occurs here. Never publish a fingerprint before fence completion. */
static int final_game_sample(VkDevice dev,VkQueue queue,PersistentFrame *c,int *in_flight,uint32_t frame,DaytonaVulkanStats *stats){
    const uint32_t game_h=QUAD_H*c->scale;
    const uint32_t game_w=c->logical_w*c->scale, game_bytes=game_w*game_h*4u;
    int rc=1;void *mapped=NULL;
    REQUIRE(c->ready && frame>0 && !*in_flight && stats->last_readback_frame<frame);
    CHECK(p_vkResetCommandBuffer(c->cmd,0));CHECK(p_vkResetFences(dev,1,&c->fence));
    VkCommandBufferBeginInfo begin={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    CHECK(p_vkBeginCommandBuffer(c->cmd,&begin));
    VkBufferImageCopy copy={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={game_w,game_h,1}};
    p_vkCmdCopyImageToBuffer(c->cmd,c->color.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,c->readback.buf,1,&copy);
    VkBufferMemoryBarrier bb={.sType=VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.buffer=c->readback.buf,.size=VK_WHOLE_SIZE};
    p_vkCmdPipelineBarrier(c->cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,0,NULL,1,&bb,0,NULL);
    CHECK(p_vkEndCommandBuffer(c->cmd));
    VkSubmitInfo si={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&c->cmd};
    *in_flight=1;CHECK(p_vkQueueSubmit(queue,1,&si,c->fence));CHECK(p_vkWaitForFences(dev,1,&c->fence,VK_TRUE,UINT64_C(10000000000)));*in_flight=0;
    CHECK(p_vkMapMemory(dev,c->readback.mem,0,game_bytes,0,&mapped));REQUIRE(mapped);
    const uint8_t *actual=mapped;uint64_t fnv=real_fnv(actual,game_bytes);uint32_t nonblack=0;
    for(uint32_t i=0;i<game_w*game_h;i++)if(real_u32(actual+4*i)&0xffffffu)nonblack++;
    stats->last_gpu_fnv=fnv;stats->last_nonblack=nonblack;stats->last_readback_frame=frame;
    error_note("D06F4K SAMPLE EXTENT frame=%u width=%u height=%u",frame,game_w,game_h);
    error_note("D06F4I FINGERPRINT frame=%u hash=%016llx nonblack=%u final=1",frame,(unsigned long long)fnv,nonblack);rc=0;
done:
    if(mapped)p_vkUnmapMemory(dev,c->readback.mem);
    return rc;
}

static int model2_pipeline_session(VkDevice dev,VkQueue queue,uint32_t qfamily,const VkPhysicalDeviceMemoryProperties *mp,int *in_flight,LiveDisplay *display,DaytonaVulkanSession session,void *user,DaytonaVulkanStats *stats) {
    int rc=1;
    VkShaderModule mods[30]={0};
    VkDescriptorSetLayout sets[5]={0}; /* empty, UBO, poly, quad, tiles */
    VkPipelineLayout layouts[3]={0};
    VkPipeline pipes[20]={0};
    VkRenderPass pass=VK_NULL_HANDLE;
    PFN_vkCreateDescriptorSetLayout create_set=(PFN_vkCreateDescriptorSetLayout)p_vkGetDeviceProcAddr(dev,"vkCreateDescriptorSetLayout");
    PFN_vkDestroyDescriptorSetLayout destroy_set=(PFN_vkDestroyDescriptorSetLayout)p_vkGetDeviceProcAddr(dev,"vkDestroyDescriptorSetLayout");
    REQUIRE(create_set && destroy_set);
    const uint32_t *code[]={k_vs_poly_spv,k_ps_poly_spv_scale1,k_vs_quad_spv,k_ps_quad_spv,k_ps_tiles_back_spv_scale1,k_ps_tiles_front_spv_scale1,k_vs_poly_spv,k_ps_poly_spv_scale2,k_vs_quad_spv,k_ps_quad_spv,k_ps_tiles_back_spv_scale2,k_ps_tiles_front_spv_scale2,k_vs_poly_spv,k_ps_poly_spv_scale3,k_vs_quad_spv,k_ps_quad_spv,k_ps_tiles_back_spv_scale3,k_ps_tiles_front_spv_scale3,k_vs_poly_spv,k_ps_poly_spv_scale4,k_vs_quad_spv,k_ps_quad_spv,k_ps_tiles_back_spv_scale4,k_ps_tiles_front_spv_scale4,k_vs_poly_spv,k_ps_poly_spv,k_vs_quad_spv,k_ps_quad_spv,k_ps_tiles_back_spv,k_ps_tiles_front_spv};
    const size_t sizes[]={sizeof k_vs_poly_spv,sizeof k_ps_poly_spv_scale1,sizeof k_vs_quad_spv,sizeof k_ps_quad_spv,sizeof k_ps_tiles_back_spv_scale1,sizeof k_ps_tiles_front_spv_scale1,sizeof k_vs_poly_spv,sizeof k_ps_poly_spv_scale2,sizeof k_vs_quad_spv,sizeof k_ps_quad_spv,sizeof k_ps_tiles_back_spv_scale2,sizeof k_ps_tiles_front_spv_scale2,sizeof k_vs_poly_spv,sizeof k_ps_poly_spv_scale3,sizeof k_vs_quad_spv,sizeof k_ps_quad_spv,sizeof k_ps_tiles_back_spv_scale3,sizeof k_ps_tiles_front_spv_scale3,sizeof k_vs_poly_spv,sizeof k_ps_poly_spv_scale4,sizeof k_vs_quad_spv,sizeof k_ps_quad_spv,sizeof k_ps_tiles_back_spv_scale4,sizeof k_ps_tiles_front_spv_scale4,sizeof k_vs_poly_spv,sizeof k_ps_poly_spv,sizeof k_vs_quad_spv,sizeof k_ps_quad_spv,sizeof k_ps_tiles_back_spv,sizeof k_ps_tiles_front_spv};
    const char *names[]={"vs_poly","ps_poly","vs_quad","ps_quad","ps_tiles_back","ps_tiles_front"};
    for(unsigned i=0;i<30;i++){
        VkShaderModuleCreateInfo ci={.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,.codeSize=sizes[i],.pCode=code[i]};
        note("MODEL2 BEFORE MODULE %s",names[i%6]);
        CHECK(p_vkCreateShaderModule(dev,&ci,NULL,&mods[i])); REQUIRE(mods[i]);
        note("MODEL2 MODULE %s bytes=%zu PASS",names[i%6],sizes[i]);
    }
    VkDescriptorSetLayoutBinding ubo={.binding=0,.descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_VERTEX_BIT};
    VkDescriptorSetLayoutBinding ssbo[3]={0};
    for(unsigned i=0;i<3;i++)ssbo[i]=(VkDescriptorSetLayoutBinding){.binding=i,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_FRAGMENT_BIT};
    VkDescriptorSetLayoutBinding sampler={.binding=0,.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_FRAGMENT_BIT};
    const VkDescriptorSetLayoutBinding *bindings[]={NULL,&ubo,ssbo,&sampler,ssbo};
    const uint32_t counts[]={0,1,3,1,2};
    for(unsigned i=0;i<5;i++){
        VkDescriptorSetLayoutCreateInfo ci={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=counts[i],.pBindings=bindings[i]};
        CHECK(create_set(dev,&ci,NULL,&sets[i])); REQUIRE(sets[i]);
    }
    for(unsigned i=0;i<3;i++){
        VkDescriptorSetLayout ordered[]={sets[0],sets[1],sets[2+i]};
        VkPipelineLayoutCreateInfo ci={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=3,.pSetLayouts=ordered};
        CHECK(p_vkCreatePipelineLayout(dev,&ci,NULL,&layouts[i])); REQUIRE(layouts[i]);
    }
    VkAttachmentDescription attachments[2]={
        {.format=VK_FORMAT_B8G8R8A8_UNORM,.samples=VK_SAMPLE_COUNT_1_BIT,.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR,.storeOp=VK_ATTACHMENT_STORE_OP_STORE,.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE,.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED,.finalLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},
        {.format=VK_FORMAT_D16_UNORM,.samples=VK_SAMPLE_COUNT_1_BIT,.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR,.storeOp=VK_ATTACHMENT_STORE_OP_DONT_CARE,.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE,.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED,.finalLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL}};
    VkAttachmentReference color={0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},depth={1,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sub={.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS,.colorAttachmentCount=1,.pColorAttachments=&color,.pDepthStencilAttachment=&depth};
    VkRenderPassCreateInfo ri={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,.attachmentCount=2,.pAttachments=attachments,.subpassCount=1,.pSubpasses=&sub};
    CHECK(p_vkCreateRenderPass(dev,&ri,NULL,&pass)); REQUIRE(pass);
    VkVertexInputBindingDescription vb={.binding=0,.stride=64,.inputRate=VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription poly[]={
        {0,0,VK_FORMAT_R32G32_SFLOAT,0},{1,0,VK_FORMAT_R32_SFLOAT,8},{2,0,VK_FORMAT_R32G32B32_SFLOAT,12},
        {3,0,VK_FORMAT_R32G32B32A32_SFLOAT,24},{4,0,VK_FORMAT_R32G32B32A32_UINT,40},{5,0,VK_FORMAT_R32G32_UINT,56}};
    const VkVertexInputAttributeDescription quad[]={{0,0,VK_FORMAT_R32G32_SFLOAT,0},{1,0,VK_FORMAT_R32G32_SFLOAT,8}};
    VkPipelineVertexInputStateCreateInfo vin={.sType=VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,.vertexBindingDescriptionCount=1,.pVertexBindingDescriptions=&vb};
    VkPipelineInputAssemblyStateCreateInfo ia={.sType=VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
    VkViewport viewport={0,0,496,384,0,1}; VkRect2D scissor={{0,0},{496,384}};
    VkPipelineViewportStateCreateInfo vp={.sType=VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,.viewportCount=1,.pViewports=&viewport,.scissorCount=1,.pScissors=&scissor};
    VkDynamicState dynamics[]={VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dy={.sType=VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,.dynamicStateCount=2,.pDynamicStates=dynamics};
    VkPipelineRasterizationStateCreateInfo rast={.sType=VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,.polygonMode=VK_POLYGON_MODE_FILL,.cullMode=VK_CULL_MODE_NONE,.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE,.lineWidth=1};
    VkPipelineMultisampleStateCreateInfo ms={.sType=VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT};
    VkPipelineDepthStencilStateCreateInfo ds={.sType=VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,.depthCompareOp=VK_COMPARE_OP_LESS};
    VkPipelineColorBlendAttachmentState ca={.colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT|VK_COLOR_COMPONENT_A_BIT};
    VkPipelineColorBlendStateCreateInfo cb={.sType=VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,.attachmentCount=1,.pAttachments=&ca};
    VkPipelineShaderStageCreateInfo stages[2]={{.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_VERTEX_BIT,.pName="main"},{.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_FRAGMENT_BIT,.pName="main"}};
    VkGraphicsPipelineCreateInfo gp={.sType=VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,.stageCount=2,.pStages=stages,.pVertexInputState=&vin,.pInputAssemblyState=&ia,.pViewportState=&vp,.pRasterizationState=&rast,.pMultisampleState=&ms,.pDepthStencilState=&ds,.pColorBlendState=&cb,.pDynamicState=&dy,.renderPass=pass,.subpass=0};
    const char *labels[]={"polygon","quad","tiles_back","tiles_front"};
    for(unsigned s=0;s<5;s++)for(unsigned i=0;i<4;i++){
        vb.stride=i?16:64; vin.vertexAttributeDescriptionCount=i?2:6; vin.pVertexAttributeDescriptions=i?quad:poly;
        ds.depthTestEnable=ds.depthWriteEnable=i?VK_FALSE:VK_TRUE;
        stages[0].module=mods[s*6+(i?2:0)]; stages[1].module=mods[s*6+(i?i+2:1)];
        gp.layout=layouts[i<2?i:2];
        note("MODEL2 BEFORE PIPELINE %s",labels[i]);
        CHECK(p_vkCreateGraphicsPipelines(dev,VK_NULL_HANDLE,1,&gp,NULL,&pipes[s*4+i])); REQUIRE(pipes[s*4+i]);
        note("MODEL2 PIPELINE %s PASS",labels[i]);
    }
    note("MODEL2 PIPELINE_CREATION PASS modules=30 pipelines=20");
    struct LiveRenderContext ctx={.dev=dev,.queue=queue,.qfamily=qfamily,.mp=mp,.pass=pass,.pipes=pipes,.layouts=layouts,.sets=sets,.in_flight=in_flight,.display=display,.stats=stats};
    /* Caller owns gameplay. All submissions happen on this thread before session returns. */
    REQUIRE(!log_failed);
    int live_rc=session(user,render_live_callback,menu_live_callback,&ctx);
    /* A submit fence does not prove completion of presentation. Idle before any teardown. */
    if(*in_flight)goto done;
    *in_flight=1;CHECK(p_vkDeviceWaitIdle(dev));*in_flight=0;
    int final_rc=0;
    if(live_rc==0 && !ctx.failed && ctx.completed && stats->last_readback_frame!=ctx.completed)
        final_rc=final_game_sample(dev,queue,&ctx.cache,in_flight,ctx.completed,stats);
    if(*in_flight)goto done;
    persistent_destroy(dev,&ctx.cache);
    if(ctx.menu_image.view)p_vkDestroyImageView(dev,ctx.menu_image.view,NULL);
    if(ctx.menu_image.image)p_vkDestroyImage(dev,ctx.menu_image.image,NULL);
    if(ctx.menu_image.mem)p_vkFreeMemory(dev,ctx.menu_image.mem,NULL);
    if(ctx.menu_upload.buf)p_vkDestroyBuffer(dev,ctx.menu_upload.buf,NULL);
    if(ctx.menu_upload.mem)p_vkFreeMemory(dev,ctx.menu_upload.mem,NULL);
    REQUIRE(live_rc==0 && final_rc==0 && !ctx.failed && ctx.completed>0 && ctx.completed==display->completed && stats->last_readback_frame==ctx.completed);
    note("SESSION_COMPLETE frames=%u image_mask=0x%x",ctx.completed,display->seen);
    rc=0;
done:
    if(*in_flight)return rc;
    for(unsigned i=0;i<20;i++)if(pipes[i])p_vkDestroyPipeline(dev,pipes[i],NULL);
    if(pass)p_vkDestroyRenderPass(dev,pass,NULL);
    for(unsigned i=0;i<3;i++)if(layouts[i])p_vkDestroyPipelineLayout(dev,layouts[i],NULL);
    for(unsigned i=0;i<5;i++)if(sets[i])destroy_set(dev,sets[i],NULL);
    for(unsigned i=0;i<30;i++)if(mods[i])p_vkDestroyShaderModule(dev,mods[i],NULL);
    if(rc)note("FAIL_MODEL2_PIPELINE_OR_QUAD");
    return rc;
}

/* Single session per process: dispatch and GPU state are not reentrant. */
int daytona_vulkan_run(FILE *out,DaytonaVulkanSession session,void *user,DaytonaVulkanStats *stats) {
    static int started;
    if(started || !out || !session || !stats)return DAYTONA_VULKAN_FAILURE;
    started=1;report=out;memset(stats,0,sizeof *stats);quiet_frame=0;log_failed=0;
    int rc=1, in_flight=0; void *mapped=NULL;
    VkInstance inst=VK_NULL_HANDLE; VkDevice dev=VK_NULL_HANDLE;
    VkSurfaceKHR surface=VK_NULL_HANDLE; VkExtent2D display_extent={0,0};
    VkImage image=VK_NULL_HANDLE; VkBuffer buf=VK_NULL_HANDLE;
    VkDeviceMemory imem=VK_NULL_HANDLE,bmem=VK_NULL_HANDLE;
    VkCommandPool pool=VK_NULL_HANDLE; VkCommandBuffer cmd=VK_NULL_HANDLE;
    VkFence fence=VK_NULL_HANDLE; VkQueue queue=VK_NULL_HANDLE;
    VkImageView view=VK_NULL_HANDLE; VkRenderPass rp=VK_NULL_HANDLE;
    VkFramebuffer fb=VK_NULL_HANDLE; VkShaderModule vs=VK_NULL_HANDLE,fs=VK_NULL_HANDLE;
    VkPipelineLayout layout=VK_NULL_HANDLE; VkPipeline pipeline=VK_NULL_HANDLE;
    VkSwapchainKHR swap=VK_NULL_HANDLE; VkImage simages[16]={0}; VkImageView sviews[16]={0};
    VkFramebuffer sfbs[16]={0}; VkSemaphore rendered[16]={0},acquired=VK_NULL_HANDLE;
    VkRenderPass srp=VK_NULL_HANDLE; VkPipeline spipe=VK_NULL_HANDLE;
    VkCommandPool spool=VK_NULL_HANDLE; VkCommandBuffer scmd=VK_NULL_HANDLE; VkFence sfence=VK_NULL_HANDLE;
    uint32_t sn=0;
    VkPhysicalDevice *devices=NULL; VkQueueFamilyProperties *families=NULL;
    const uint32_t side=64, frame_bytes=64*64*4;
    note("D05H3B VULKAN SESSION START");
    note("CHECKPOINT file-only start returned");
    d06_log_instance_extensions();
    LOAD_I(VK_NULL_HANDLE,vkCreateInstance);
    VkApplicationInfo app={.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.pApplicationName="Daytona Vulkan",.apiVersion=VK_API_VERSION_1_3};
    const char *iext[]={VK_KHR_SURFACE_EXTENSION_NAME,VK_KHR_DISPLAY_EXTENSION_NAME};
    VkInstanceCreateInfo ici={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app,.enabledExtensionCount=2,.ppEnabledExtensionNames=iext};
    CHECK(p_vkCreateInstance(&ici,NULL,&inst));
    LOAD_I(inst,vkDestroyInstance); LOAD_I(inst,vkEnumeratePhysicalDevices);
    LOAD_I(inst,vkGetPhysicalDeviceProperties); LOAD_I(inst,vkGetPhysicalDeviceQueueFamilyProperties);
    LOAD_I(inst,vkGetPhysicalDeviceMemoryProperties); LOAD_I(inst,vkGetPhysicalDeviceFormatProperties);
    LOAD_I(inst,vkCreateDevice); LOAD_I(inst,vkGetDeviceProcAddr);
    uint32_t count=0; CHECK(p_vkEnumeratePhysicalDevices(inst,&count,NULL)); REQUIRE(count>0 && count<=64);
    devices=calloc(count,sizeof(*devices)); REQUIRE(devices);
    CHECK(p_vkEnumeratePhysicalDevices(inst,&count,devices));
    VkPhysicalDevice phy=VK_NULL_HANDLE; uint32_t qfamily=UINT32_MAX;
    for(uint32_t i=0;i<count;i++) {
        VkPhysicalDeviceProperties props; p_vkGetPhysicalDeviceProperties(devices[i],&props);
        note("GPU %u: %s vendor=%04x device=%04x type=%u api=%u",i,props.deviceName,props.vendorID,props.deviceID,(unsigned)props.deviceType,props.apiVersion);
        if(props.vendorID!=0x1002 || props.deviceType==VK_PHYSICAL_DEVICE_TYPE_CPU)continue;
        VkFormatProperties fp; p_vkGetPhysicalDeviceFormatProperties(devices[i],VK_FORMAT_R8G8B8A8_UNORM,&fp);
        if((fp.optimalTilingFeatures&(VK_FORMAT_FEATURE_TRANSFER_SRC_BIT|VK_FORMAT_FEATURE_TRANSFER_DST_BIT|VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT))!=(VK_FORMAT_FEATURE_TRANSFER_SRC_BIT|VK_FORMAT_FEATURE_TRANSFER_DST_BIT|VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT))continue;
        uint32_t n=0; p_vkGetPhysicalDeviceQueueFamilyProperties(devices[i],&n,NULL);
        if(n==0 || n>256)continue;
        families=calloc(n,sizeof(*families)); REQUIRE(families); p_vkGetPhysicalDeviceQueueFamilyProperties(devices[i],&n,families);
        for(uint32_t q=0;q<n;q++)if(families[q].queueCount && (families[q].queueFlags&VK_QUEUE_GRAPHICS_BIT)){phy=devices[i];qfamily=q;break;}
        free(families); families=NULL; if(phy)break;
    }
    REQUIRE(phy); note("Selected AMD graphics queue family %u",qfamily);
    d06_log_device_extensions(inst,phy);
    LOAD_I(inst,vkGetPhysicalDeviceDisplayPropertiesKHR); LOAD_I(inst,vkGetDisplayModePropertiesKHR);
    LOAD_I(inst,vkGetPhysicalDeviceDisplayPlanePropertiesKHR); LOAD_I(inst,vkGetDisplayPlaneSupportedDisplaysKHR);
    LOAD_I(inst,vkGetDisplayPlaneCapabilitiesKHR); LOAD_I(inst,vkCreateDisplayPlaneSurfaceKHR); LOAD_I(inst,vkDestroySurfaceKHR);
    LOAD_I(inst,vkGetPhysicalDeviceSurfaceSupportKHR); LOAD_I(inst,vkGetPhysicalDeviceSurfaceCapabilitiesKHR);
    LOAD_I(inst,vkGetPhysicalDeviceSurfaceFormatsKHR); LOAD_I(inst,vkGetPhysicalDeviceSurfacePresentModesKHR);
    VkDisplayPropertiesKHR displays[16]; uint32_t nd=16;
    CHECK(p_vkGetPhysicalDeviceDisplayPropertiesKHR(phy,&nd,displays)); REQUIRE(nd>0 && nd<=16);
    note("DISPLAY count=%u",nd);
    VkDisplayModePropertiesKHR modes[64]; uint32_t nm=64;
    CHECK(p_vkGetDisplayModePropertiesKHR(phy,displays[0].display,&nm,modes)); REQUIRE(nm>0 && nm<=64);
    int mode_indices[4]={-1,-1,-1,-1};daytona_output_mask=1u;
    for(uint32_t i=0;i<nm;i++) {
        VkDisplayModeParametersKHR m=modes[i].parameters;
        note("MODE %u %ux%u refresh_mHz=%u",i,m.visibleRegion.width,m.visibleRegion.height,m.refreshRate);
        unsigned slot=output_slot(m.visibleRegion.width,m.visibleRegion.height,m.refreshRate);
        if(slot){daytona_output_mask|=1u<<slot;if(mode_indices[slot]<0)mode_indices[slot]=(int)i;}
    }
    int best=choose_output(mode_indices,daytona_output_requested);
    REQUIRE(best>=0); display_extent=modes[best].parameters.visibleRegion;
    daytona_output_active=output_slot(display_extent.width,display_extent.height,modes[best].parameters.refreshRate);
    note("D06F4Q OUTPUT requested=%u selected=%u advertised_mask=%u fallback=%u",daytona_output_requested,daytona_output_active,daytona_output_mask,(unsigned)(daytona_output_requested!=0 && daytona_output_requested!=daytona_output_active));
    note("SELECTED_MODE %ux%u refresh_mHz=%u",display_extent.width,display_extent.height,modes[best].parameters.refreshRate);
    VkDisplayPlanePropertiesKHR planes[16]; uint32_t np=16,plane=UINT32_MAX;
    CHECK(p_vkGetPhysicalDeviceDisplayPlanePropertiesKHR(phy,&np,planes)); REQUIRE(np>0 && np<=16);
    VkDisplayPlaneCapabilitiesKHR pc={0};
    for(uint32_t i=0;i<np;i++){
        VkDisplayKHR supported[16]; uint32_t ns=16;
        CHECK(p_vkGetDisplayPlaneSupportedDisplaysKHR(phy,i,&ns,supported)); REQUIRE(ns<=16);
        for(uint32_t j=0;j<ns;j++)if(supported[j]==displays[0].display){
            CHECK(p_vkGetDisplayPlaneCapabilitiesKHR(phy,modes[best].displayMode,i,&pc));
            if((pc.supportedAlpha&VK_DISPLAY_PLANE_ALPHA_OPAQUE_BIT_KHR) && display_extent.width>=pc.minSrcExtent.width && display_extent.width<=pc.maxSrcExtent.width && display_extent.height>=pc.minSrcExtent.height && display_extent.height<=pc.maxSrcExtent.height && display_extent.width>=pc.minDstExtent.width && display_extent.width<=pc.maxDstExtent.width && display_extent.height>=pc.minDstExtent.height && display_extent.height<=pc.maxDstExtent.height){plane=i;break;}
        }
        if(plane!=UINT32_MAX)break;
    }
    REQUIRE(plane!=UINT32_MAX && (displays[0].supportedTransforms&VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR));
    VkDisplaySurfaceCreateInfoKHR dsi={.sType=VK_STRUCTURE_TYPE_DISPLAY_SURFACE_CREATE_INFO_KHR,.displayMode=modes[best].displayMode,.planeIndex=plane,.planeStackIndex=planes[plane].currentStackIndex,.transform=VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR,.globalAlpha=1.f,.alphaMode=VK_DISPLAY_PLANE_ALPHA_OPAQUE_BIT_KHR,.imageExtent=display_extent};
    CHECK(p_vkCreateDisplayPlaneSurfaceKHR(inst,&dsi,NULL,&surface));
    VkBool32 present=VK_FALSE; CHECK(p_vkGetPhysicalDeviceSurfaceSupportKHR(phy,qfamily,surface,&present)); REQUIRE(present);
    note("PRESENT_QUEUE family=%u plane=%u",qfamily,plane);
    float priority=1.f;
    VkDeviceQueueCreateInfo qi={.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,.queueFamilyIndex=qfamily,.queueCount=1,.pQueuePriorities=&priority};
    const char *dext[]={VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    VkDeviceCreateInfo di={.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,.queueCreateInfoCount=1,.pQueueCreateInfos=&qi,.enabledExtensionCount=1,.ppEnabledExtensionNames=dext};
    CHECK(p_vkCreateDevice(phy,&di,NULL,&dev));
    LOAD_D(vkCreateSwapchainKHR); LOAD_D(vkDestroySwapchainKHR); LOAD_D(vkGetSwapchainImagesKHR); LOAD_D(vkAcquireNextImageKHR); LOAD_D(vkQueuePresentKHR); LOAD_D(vkCreateSemaphore); LOAD_D(vkDestroySemaphore); LOAD_D(vkResetCommandBuffer); LOAD_D(vkResetFences); LOAD_D(vkDeviceWaitIdle);
    LOAD_D(vkDestroyDevice); LOAD_D(vkGetDeviceQueue); LOAD_D(vkCreateImage); LOAD_D(vkDestroyImage);
    LOAD_D(vkGetImageMemoryRequirements); LOAD_D(vkAllocateMemory); LOAD_D(vkFreeMemory); LOAD_D(vkBindImageMemory);
    LOAD_D(vkCreateBuffer); LOAD_D(vkDestroyBuffer); LOAD_D(vkGetBufferMemoryRequirements); LOAD_D(vkBindBufferMemory);
    LOAD_D(vkCreateCommandPool); LOAD_D(vkDestroyCommandPool); LOAD_D(vkAllocateCommandBuffers); LOAD_D(vkBeginCommandBuffer);
    LOAD_D(vkCmdPipelineBarrier); LOAD_D(vkCmdClearColorImage); LOAD_D(vkCmdCopyImageToBuffer); LOAD_D(vkCmdBlitImage); LOAD_D(vkEndCommandBuffer);
    LOAD_D(vkCreateFence); LOAD_D(vkDestroyFence); LOAD_D(vkQueueSubmit); LOAD_D(vkWaitForFences);
    LOAD_D(vkMapMemory); LOAD_D(vkUnmapMemory); LOAD_D(vkInvalidateMappedMemoryRanges);
    LOAD_D(vkCreateImageView);
    LOAD_D(vkDestroyImageView);
    LOAD_D(vkCreateRenderPass);
    LOAD_D(vkDestroyRenderPass);
    LOAD_D(vkCreateFramebuffer);
    LOAD_D(vkDestroyFramebuffer);
    LOAD_D(vkCreateShaderModule);
    LOAD_D(vkDestroyShaderModule);
    LOAD_D(vkCreatePipelineLayout);
    LOAD_D(vkDestroyPipelineLayout);
    LOAD_D(vkCreateGraphicsPipelines);
    LOAD_D(vkDestroyPipeline);
    LOAD_D(vkCmdBeginRenderPass);
    LOAD_D(vkCmdEndRenderPass);
    LOAD_D(vkCmdBindPipeline);
    LOAD_D(vkCmdDraw);
    LOAD_D(vkCreateSampler); LOAD_D(vkDestroySampler); LOAD_D(vkCreateDescriptorPool); LOAD_D(vkDestroyDescriptorPool); LOAD_D(vkAllocateDescriptorSets); LOAD_D(vkUpdateDescriptorSets); LOAD_D(vkCmdCopyBufferToImage); LOAD_D(vkCmdSetViewport); LOAD_D(vkCmdSetScissor); LOAD_D(vkCmdBindDescriptorSets); LOAD_D(vkCmdBindVertexBuffers);
    p_vkGetDeviceQueue(dev,qfamily,0,&queue); REQUIRE(queue);
    VkPhysicalDeviceMemoryProperties mp; p_vkGetPhysicalDeviceMemoryProperties(phy,&mp);
    VkImageCreateInfo ii={.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,.imageType=VK_IMAGE_TYPE_2D,.format=VK_FORMAT_R8G8B8A8_UNORM,.extent={side,side,1},.mipLevels=1,.arrayLayers=1,.samples=VK_SAMPLE_COUNT_1_BIT,.tiling=VK_IMAGE_TILING_OPTIMAL,.usage=VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,.sharingMode=VK_SHARING_MODE_EXCLUSIVE,.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED};
    CHECK(p_vkCreateImage(dev,&ii,NULL,&image));
    VkMemoryRequirements ir,br; p_vkGetImageMemoryRequirements(dev,image,&ir);
    uint32_t it=memtype(&mp,ir.memoryTypeBits,0,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT); REQUIRE(it!=UINT32_MAX);
    VkMemoryAllocateInfo ia={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=ir.size,.memoryTypeIndex=it};
    CHECK(p_vkAllocateMemory(dev,&ia,NULL,&imem)); CHECK(p_vkBindImageMemory(dev,image,imem,0));
    VkBufferCreateInfo bi={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.size=3*frame_bytes,.usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT,.sharingMode=VK_SHARING_MODE_EXCLUSIVE};
    CHECK(p_vkCreateBuffer(dev,&bi,NULL,&buf)); p_vkGetBufferMemoryRequirements(dev,buf,&br);
    uint32_t bt=memtype(&mp,br.memoryTypeBits,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT); REQUIRE(bt!=UINT32_MAX);
    VkMemoryAllocateInfo ba={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=br.size,.memoryTypeIndex=bt};
    CHECK(p_vkAllocateMemory(dev,&ba,NULL,&bmem)); CHECK(p_vkBindBufferMemory(dev,buf,bmem,0));
    note("Memory types image=%u readback=%u coherent=%u",it,bt,(unsigned)!!(mp.memoryTypes[bt].propertyFlags&VK_MEMORY_PROPERTY_HOST_COHERENT_BIT));

    VkImageViewCreateInfo vi={.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,.image=image,.viewType=VK_IMAGE_VIEW_TYPE_2D,.format=VK_FORMAT_R8G8B8A8_UNORM,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
    CHECK(p_vkCreateImageView(dev,&vi,NULL,&view));
    VkAttachmentDescription ad={.format=VK_FORMAT_R8G8B8A8_UNORM,.samples=VK_SAMPLE_COUNT_1_BIT,.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR,.storeOp=VK_ATTACHMENT_STORE_OP_STORE,.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE,.initialLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,.finalLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkAttachmentReference ar={0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sub={.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS,.colorAttachmentCount=1,.pColorAttachments=&ar};
    VkRenderPassCreateInfo ri={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,.attachmentCount=1,.pAttachments=&ad,.subpassCount=1,.pSubpasses=&sub};
    CHECK(p_vkCreateRenderPass(dev,&ri,NULL,&rp));
    VkFramebufferCreateInfo fbi={.sType=VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,.renderPass=rp,.attachmentCount=1,.pAttachments=&view,.width=side,.height=side,.layers=1};
    CHECK(p_vkCreateFramebuffer(dev,&fbi,NULL,&fb));
    VkShaderModuleCreateInfo vmi={.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,.codeSize=sizeof(triangle_vert),.pCode=triangle_vert};
    VkShaderModuleCreateInfo fmi={.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,.codeSize=sizeof(triangle_frag),.pCode=triangle_frag};
    CHECK(p_vkCreateShaderModule(dev,&vmi,NULL,&vs)); CHECK(p_vkCreateShaderModule(dev,&fmi,NULL,&fs));
    VkPipelineLayoutCreateInfo li={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    CHECK(p_vkCreatePipelineLayout(dev,&li,NULL,&layout));
    VkPipelineShaderStageCreateInfo stages[2]={
        {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_VERTEX_BIT,.module=vs,.pName="main"},
        {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_FRAGMENT_BIT,.module=fs,.pName="main"}};
    VkPipelineVertexInputStateCreateInfo vin={.sType=VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ia_state={.sType=VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
    VkViewport viewport={.x=0,.y=0,.width=(float)side,.height=(float)side,.minDepth=0,.maxDepth=1};
    VkRect2D scissor={{0,0},{side,side}};
    VkPipelineViewportStateCreateInfo vp={.sType=VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,.viewportCount=1,.pViewports=&viewport,.scissorCount=1,.pScissors=&scissor};
    VkPipelineRasterizationStateCreateInfo rast={.sType=VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,.polygonMode=VK_POLYGON_MODE_FILL,.cullMode=VK_CULL_MODE_NONE,.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE,.lineWidth=1.f};
    VkPipelineMultisampleStateCreateInfo ms={.sType=VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT};
    VkPipelineColorBlendAttachmentState ca={.colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT|VK_COLOR_COMPONENT_A_BIT};
    VkPipelineColorBlendStateCreateInfo cb={.sType=VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,.attachmentCount=1,.pAttachments=&ca};
    VkGraphicsPipelineCreateInfo gp={.sType=VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,.stageCount=2,.pStages=stages,.pVertexInputState=&vin,.pInputAssemblyState=&ia_state,.pViewportState=&vp,.pRasterizationState=&rast,.pMultisampleState=&ms,.pColorBlendState=&cb,.layout=layout,.renderPass=rp,.subpass=0};
    CHECK(p_vkCreateGraphicsPipelines(dev,VK_NULL_HANDLE,1,&gp,NULL,&pipeline));
    VkCommandPoolCreateInfo pi={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,.queueFamilyIndex=qfamily};
    CHECK(p_vkCreateCommandPool(dev,&pi,NULL,&pool));
    VkCommandBufferAllocateInfo cai={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,.commandPool=pool,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=1};
    CHECK(p_vkAllocateCommandBuffers(dev,&cai,&cmd));
    VkCommandBufferBeginInfo cbi={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT}; CHECK(p_vkBeginCommandBuffer(cmd,&cbi));
    VkImageSubresourceRange range={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
    const VkClearColorValue colors[2]={ {.float32={1,0,1,1}}, {.float32={0,1,0,1}} };
    for(uint32_t i=0;i<2;i++) {
        VkImageMemoryBarrier ib={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.srcAccessMask=i?VK_ACCESS_TRANSFER_READ_BIT:0,.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.oldLayout=i?VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:VK_IMAGE_LAYOUT_UNDEFINED,.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.image=image,.subresourceRange=range};
        p_vkCmdPipelineBarrier(cmd,i?VK_PIPELINE_STAGE_TRANSFER_BIT:VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,0,NULL,1,&ib);
        p_vkCmdClearColorImage(cmd,image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,&colors[i],1,&range);
        ib.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT; ib.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT; ib.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL; ib.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        p_vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,0,NULL,1,&ib);
        VkBufferImageCopy copy={.bufferOffset=(VkDeviceSize)i*frame_bytes,.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={side,side,1}};
        p_vkCmdCopyImageToBuffer(cmd,image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,buf,1,&copy);
    }

    VkImageMemoryBarrier color_barrier={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_TRANSFER_READ_BIT,.dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,.newLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.image=image,.subresourceRange=range};
    p_vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,0,0,NULL,0,NULL,1,&color_barrier);
    VkClearValue bg={.color.float32={0,0,1,1}};
    VkRenderPassBeginInfo rbi={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,.renderPass=rp,.framebuffer=fb,.renderArea={{0,0},{side,side}},.clearValueCount=1,.pClearValues=&bg};
    note("RECORD TRIANGLE DRAW");
    p_vkCmdBeginRenderPass(cmd,&rbi,VK_SUBPASS_CONTENTS_INLINE);
    p_vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline);
    p_vkCmdDraw(cmd,3,1,0,0);
    p_vkCmdEndRenderPass(cmd);
    color_barrier.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT; color_barrier.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
    color_barrier.oldLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL; color_barrier.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    p_vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,0,NULL,1,&color_barrier);
    VkBufferImageCopy tc={.bufferOffset=2*(VkDeviceSize)frame_bytes,.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={side,side,1}};
    p_vkCmdCopyImageToBuffer(cmd,image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,buf,1,&tc);
    VkBufferMemoryBarrier bb={.sType=VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.buffer=buf,.offset=0,.size=VK_WHOLE_SIZE};
    p_vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,0,NULL,1,&bb,0,NULL);
    CHECK(p_vkEndCommandBuffer(cmd)); VkFenceCreateInfo fi={.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO}; CHECK(p_vkCreateFence(dev,&fi,NULL,&fence));
    VkSubmitInfo si={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&cmd};
    note("SUBMIT GPU WORK"); in_flight=1; CHECK(p_vkQueueSubmit(queue,1,&si,fence)); CHECK(p_vkWaitForFences(dev,1,&fence,VK_TRUE,10000000000ULL)); in_flight=0;
    CHECK(p_vkMapMemory(dev,bmem,0,VK_WHOLE_SIZE,0,&mapped)); REQUIRE(mapped);
    if(!(mp.memoryTypes[bt].propertyFlags&VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)) { VkMappedMemoryRange mr={.sType=VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,.memory=bmem,.offset=0,.size=VK_WHOLE_SIZE}; CHECK(p_vkInvalidateMappedMemoryRanges(dev,1,&mr)); }
    const uint8_t expected[2][4]={{255,0,255,255},{0,255,0,255}}; uint32_t mismatch=0;
    for(uint32_t i=0;i<2;i++)for(uint32_t j=0;j<side*side;j++)if(memcmp((const uint8_t*)mapped+i*frame_bytes+4*j,expected[i],4))mismatch++;

    note("READBACK pixels=%u mismatched=%u",2*side*side,mismatch); REQUIRE(mismatch==0);
    const uint8_t red[4]={255,0,0,255}, blue[4]={0,0,255,255};
    uint32_t red_count=0,blue_count=0,triangle_mismatch=0;
    const uint8_t *pixels=(const uint8_t*)mapped+2*frame_bytes;
    for(uint32_t y=0;y<side;y++)for(uint32_t x=0;x<side;x++){
        const uint8_t *pixel=pixels+4*(y*side+x);
        int inside=x>=8 && y>=8 && x+y<=63;
        if(!memcmp(pixel,red,4))red_count++;
        if(!memcmp(pixel,blue,4))blue_count++;
        if(memcmp(pixel,inside?red:blue,4))triangle_mismatch++;
    }
    note("TRIANGLE pixels=%u red=%u blue=%u mismatched=%u",side*side,red_count,blue_count,triangle_mismatch);
    REQUIRE(triangle_mismatch==0 && red_count==1176 && blue_count==2920);
    note("OFFSCREEN_CONTROL_PASS pixels=12288");
    VkSurfaceCapabilitiesKHR caps; CHECK(p_vkGetPhysicalDeviceSurfaceCapabilitiesKHR(phy,surface,&caps));
    note("LIVE DISPLAY SURFACE usage=0x%x",(unsigned)caps.supportedUsageFlags);
    REQUIRE((caps.supportedUsageFlags&(VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT))==(VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT));
    VkSurfaceFormatKHR formats[64]; uint32_t nf=64;
    CHECK(p_vkGetPhysicalDeviceSurfaceFormatsKHR(phy,surface,&nf,formats)); REQUIRE(nf>0 && nf<=64);
    int fmt=-1;
    for(uint32_t i=0;i<nf;i++){
        note("SURFACE_FORMAT %d colorspace=%d",(int)formats[i].format,(int)formats[i].colorSpace);
        if(fmt<0 && formats[i].format==VK_FORMAT_B8G8R8A8_UNORM)fmt=(int)i;
    }
    REQUIRE(fmt>=0); VkSurfaceFormatKHR chosen=formats[fmt];
    VkFormatProperties blitfp;p_vkGetPhysicalDeviceFormatProperties(phy,chosen.format,&blitfp);
    note("LIVE DISPLAY FORMAT format=%d optimal=0x%x",(int)chosen.format,(unsigned)blitfp.optimalTilingFeatures);
    VkFormatProperties sourcefp;p_vkGetPhysicalDeviceFormatProperties(phy,VK_FORMAT_B8G8R8A8_UNORM,&sourcefp);
    REQUIRE((sourcefp.optimalTilingFeatures&VK_FORMAT_FEATURE_BLIT_SRC_BIT)!=0 && (blitfp.optimalTilingFeatures&VK_FORMAT_FEATURE_BLIT_DST_BIT)!=0);
    daytona_linear_available=(sourcefp.optimalTilingFeatures&VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT)!=0;
    note("D06F4Q FILTER_CAPABILITY source_features=0x%x destination_features=0x%x linear=%u",(unsigned)sourcefp.optimalTilingFeatures,(unsigned)blitfp.optimalTilingFeatures,daytona_linear_available);
    VkPresentModeKHR pmodes[16]; uint32_t npm=16;
    CHECK(p_vkGetPhysicalDeviceSurfacePresentModesKHR(phy,surface,&npm,pmodes)); REQUIRE(npm>0 && npm<=16);
    int fifo=0; for(uint32_t i=0;i<npm;i++){note("PRESENT_MODE_SUPPORTED index=%u value=%d",i,(int)pmodes[i]);if(pmodes[i]==VK_PRESENT_MODE_FIFO_KHR)fifo=1;} REQUIRE(fifo);
    note("PRESENT_MODE_SELECTED value=%d",(int)VK_PRESENT_MODE_FIFO_KHR);
    VkExtent2D ext=caps.currentExtent.width!=UINT32_MAX?caps.currentExtent:display_extent;
    REQUIRE(ext.width==display_extent.width && ext.height==display_extent.height);
    REQUIRE(ext.width>=caps.minImageExtent.width && ext.width<=caps.maxImageExtent.width && ext.height>=caps.minImageExtent.height && ext.height<=caps.maxImageExtent.height && ext.width>0 && ext.height>0 && ext.width<=3840 && ext.height<=2160);
    uint32_t minimg=caps.minImageCount<3?3:caps.minImageCount;
    if(caps.maxImageCount && minimg>caps.maxImageCount)minimg=caps.maxImageCount;
    REQUIRE(minimg>=caps.minImageCount && minimg<=16 && caps.maxImageArrayLayers>=1);
    VkCompositeAlphaFlagBitsKHR alpha=VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    if(!(caps.supportedCompositeAlpha&alpha))alpha=(VkCompositeAlphaFlagBitsKHR)(caps.supportedCompositeAlpha & (0u-caps.supportedCompositeAlpha));
    REQUIRE(alpha!=0);
    VkSwapchainCreateInfoKHR sci={.sType=VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,.surface=surface,.minImageCount=minimg,.imageFormat=chosen.format,.imageColorSpace=chosen.colorSpace,.imageExtent=ext,.imageArrayLayers=1,.imageUsage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT,.imageSharingMode=VK_SHARING_MODE_EXCLUSIVE,.preTransform=caps.currentTransform,.compositeAlpha=alpha,.presentMode=VK_PRESENT_MODE_FIFO_KHR,.clipped=VK_TRUE};
    CHECK(p_vkCreateSwapchainKHR(dev,&sci,NULL,&swap));
    sn=16; CHECK(p_vkGetSwapchainImagesKHR(dev,swap,&sn,simages)); REQUIRE(sn>0 && sn<=16);
    note("SWAPCHAIN %ux%u images=%u format=%d FIFO=1",ext.width,ext.height,sn,(int)chosen.format);
    VkAttachmentDescription sad=ad; sad.format=chosen.format; sad.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED; sad.finalLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    VkSubpassDependency dep={.srcSubpass=VK_SUBPASS_EXTERNAL,.dstSubpass=0,.srcStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,.dstStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,.dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT};
    VkRenderPassCreateInfo sri=ri; sri.pAttachments=&sad; sri.dependencyCount=1; sri.pDependencies=&dep;
    CHECK(p_vkCreateRenderPass(dev,&sri,NULL,&srp));
    VkSemaphoreCreateInfo sem={.sType=VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    for(uint32_t i=0;i<sn;i++){
        VkImageViewCreateInfo svi=vi; svi.image=simages[i]; svi.format=chosen.format;
        CHECK(p_vkCreateImageView(dev,&svi,NULL,&sviews[i]));
        VkFramebufferCreateInfo sfi=fbi; sfi.renderPass=srp; sfi.pAttachments=&sviews[i]; sfi.width=ext.width; sfi.height=ext.height;
        CHECK(p_vkCreateFramebuffer(dev,&sfi,NULL,&sfbs[i]));
        CHECK(p_vkCreateSemaphore(dev,&sem,NULL,&rendered[i]));
    }
    CHECK(p_vkCreateSemaphore(dev,&sem,NULL,&acquired));
    viewport.width=(float)ext.width; viewport.height=(float)ext.height; scissor.extent=ext;
    gp.renderPass=srp; CHECK(p_vkCreateGraphicsPipelines(dev,VK_NULL_HANDLE,1,&gp,NULL,&spipe));
    VkCommandPoolCreateInfo spi=pi; spi.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    CHECK(p_vkCreateCommandPool(dev,&spi,NULL,&spool));
    VkCommandBufferAllocateInfo sai=cai; sai.commandPool=spool; CHECK(p_vkAllocateCommandBuffers(dev,&sai,&scmd));
    CHECK(p_vkCreateFence(dev,&fi,NULL,&sfence));
    LiveDisplay display={.swap=swap,.images=simages,.rendered=rendered,.acquired=acquired,.cmd=scmd,.fence=sfence,.extent=ext,.count=sn};
    note("LIVE DISPLAY SESSION source=%ux%u target=%ux%u aspect=runtime-4:3-or-wide filter=runtime menu_filter=nearest",GAME_W,GAME_H,ext.width,ext.height);
    note("D06F4I FINGERPRINT_POLICY first=1 interval=60 final=1; presentation every frame");
    note("D06F4I EXPERIMENT max_logical=662x384 max_render=%ux%u menu=496x384 readback_bytes=%u scale=%u",GAME_W,GAME_H,GAME_BYTES,GAME_SCALE);
    REQUIRE(!log_failed);
    int live_rc=model2_pipeline_session(dev,queue,qfamily,&mp,&in_flight,&display,session,user,stats);
    if(live_rc){note("SESSION FAILED");goto done;}
    rc=0;
done:
    if(in_flight){note("FAIL_GPU_WORK_MAY_BE_IN_FLIGHT; no unsafe resource destruction");}
    else {
        if(sfence)p_vkDestroyFence(dev,sfence,NULL);
        if(spool)p_vkDestroyCommandPool(dev,spool,NULL);
        if(spipe)p_vkDestroyPipeline(dev,spipe,NULL);
        if(acquired)p_vkDestroySemaphore(dev,acquired,NULL);
        for(uint32_t i=0;i<16;i++){
            if(rendered[i])p_vkDestroySemaphore(dev,rendered[i],NULL);
            if(sfbs[i])p_vkDestroyFramebuffer(dev,sfbs[i],NULL);
            if(sviews[i])p_vkDestroyImageView(dev,sviews[i],NULL);
        }
        if(srp)p_vkDestroyRenderPass(dev,srp,NULL);
        if(swap)p_vkDestroySwapchainKHR(dev,swap,NULL);
        if(mapped)p_vkUnmapMemory(dev,bmem);
        if(fence)p_vkDestroyFence(dev,fence,NULL);
        if(pool)p_vkDestroyCommandPool(dev,pool,NULL);
        if(pipeline)p_vkDestroyPipeline(dev,pipeline,NULL);
        if(layout)p_vkDestroyPipelineLayout(dev,layout,NULL);
        if(vs)p_vkDestroyShaderModule(dev,vs,NULL);
        if(fs)p_vkDestroyShaderModule(dev,fs,NULL);
        if(fb)p_vkDestroyFramebuffer(dev,fb,NULL);
        if(rp)p_vkDestroyRenderPass(dev,rp,NULL);
        if(view)p_vkDestroyImageView(dev,view,NULL);
        if(buf)p_vkDestroyBuffer(dev,buf,NULL);
        if(image)p_vkDestroyImage(dev,image,NULL);
        if(bmem)p_vkFreeMemory(dev,bmem,NULL);
        if(imem)p_vkFreeMemory(dev,imem,NULL);
        if(dev && p_vkDestroyDevice)p_vkDestroyDevice(dev,NULL);
        if(surface && p_vkDestroySurfaceKHR)p_vkDestroySurfaceKHR(inst,surface,NULL);
        if(inst && p_vkDestroyInstance)p_vkDestroyInstance(inst,NULL);
    }
    free(families);free(devices);
    stats->gpu_uncertain=(unsigned)!!in_flight;
    note("MENU_SESSION_TOTAL presents=%u",stats->menu_presented);
    note("SESSION_STATUS rc=%d gpu_uncertain=%u frames=%u last_readback_frame=%u last_gpu_fnv=%016llx nonblack=%u",rc,stats->gpu_uncertain,stats->presented,stats->last_readback_frame,(unsigned long long)stats->last_gpu_fnv,stats->last_nonblack);
    if(fflush(report)!=0)log_failed=1;
    report=NULL;
    if(in_flight)return DAYTONA_VULKAN_GPU_UNCERTAIN;
    return (rc || log_failed)?DAYTONA_VULKAN_FAILURE:DAYTONA_VULKAN_OK;
}


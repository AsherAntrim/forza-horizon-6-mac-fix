// Streams block-compressed sparse textures through a Vulkan driver like vkd3d-proton does, and reads them back.  SPDX-License-Identifier: LGPL-2.1-or-later
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define F(X) X(CreateDevice) X(GetPhysicalDeviceMemoryProperties) X(EnumeratePhysicalDevices) X(GetDeviceProcAddr)
#define D(X) X(GetDeviceQueue) X(CreateImage) X(DestroyImage) X(GetImageMemoryRequirements) X(GetImageSparseMemoryRequirements) X(AllocateMemory) X(CreateBuffer) \
 X(GetBufferMemoryRequirements) X(BindBufferMemory) X(MapMemory) X(QueueBindSparse) X(QueueSubmit) X(QueueWaitIdle) X(CreateCommandPool) X(AllocateCommandBuffers) \
 X(BeginCommandBuffer) X(EndCommandBuffer) X(CmdCopyBufferToImage) X(CmdCopyImageToBuffer) X(CmdPipelineBarrier) X(CmdFillBuffer) X(CreateSemaphore) X(CmdCopyBuffer)
#define DECL(n) static PFN_vk##n n;
F(DECL) D(DECL)
#define CK(x) do{VkResult r=(x); if(r){printf("FAIL %s=%d line %d\n",#x,r,__LINE__);exit(1);}}while(0)
static VkDevice dev; static VkPhysicalDeviceMemoryProperties mp;
static VkBuffer mkbuf(VkDeviceSize s, VkMemoryPropertyFlags fl, void **p, VkDeviceMemory *mo){
 VkBuffer b; VkBufferCreateInfo ci={VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.size=s,.usage=VK_BUFFER_USAGE_TRANSFER_SRC_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT}; CK(CreateBuffer(dev,&ci,0,&b));
 VkMemoryRequirements r; GetBufferMemoryRequirements(dev,b,&r); uint32_t t=0; while(!((r.memoryTypeBits>>t&1)&&(mp.memoryTypes[t].propertyFlags&fl)==fl))t++;
 VkMemoryAllocateInfo ai={VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=r.size,.memoryTypeIndex=t}; VkDeviceMemory m; CK(AllocateMemory(dev,&ai,0,&m)); CK(BindBufferMemory(dev,b,m,0)); if(p)CK(MapMemory(dev,m,0,s,0,p)); if(mo)*mo=m; return b;}
int main(int c,char**v){
 void*l=dlopen(v[1],RTLD_NOW|RTLD_LOCAL); if(!l){puts(dlerror());return 1;} int rounds=c>2?atoi(v[2]):60, seed=c>3?atoi(v[3]):1, wait=c>4?atoi(v[4]):1; srand(seed);
 PFN_vkVoidFunction(*gipa)(VkInstance,const char*)=dlsym(l,"vk_icdGetInstanceProcAddr"); 
 VkApplicationInfo app={VK_STRUCTURE_TYPE_APPLICATION_INFO,.apiVersion=VK_API_VERSION_1_3}; VkInstanceCreateInfo ic={VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app}; VkInstance in; CK(((PFN_vkCreateInstance)gipa(0,"vkCreateInstance"))(&ic,0,&in));
#define L(n) n=(PFN_vk##n)gipa(in,"vk" #n);
 F(L) uint32_t n=1; VkPhysicalDevice pd; EnumeratePhysicalDevices(in,&n,&pd); GetPhysicalDeviceMemoryProperties(pd,&mp);
 VkPhysicalDeviceFeatures fe={.sparseBinding=1,.sparseResidencyBuffer=1,.sparseResidencyImage2D=1,.sparseResidencyAliased=1,.textureCompressionBC=1}; float one=1; VkDeviceQueueCreateInfo qc={VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,.queueCount=1,.pQueuePriorities=&one}; VkDeviceCreateInfo dc={VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,.queueCreateInfoCount=1,.pQueueCreateInfos=&qc,.pEnabledFeatures=&fe}; CK(CreateDevice(pd,&dc,0,&dev));
#define L2(n) n=(PFN_vk##n)GetDeviceProcAddr(dev,"vk" #n);
 D(L2) VkQueue q; GetDeviceQueue(dev,0,0,&q); VkCommandPool pool; VkCommandPoolCreateInfo pc={VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT}; CK(CreateCommandPool(dev,&pc,0,&pool)); VkCommandBuffer cb[2]; VkCommandBufferAllocateInfo ca={VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,.commandPool=pool,.commandBufferCount=2}; CK(AllocateCommandBuffers(dev,&ca,cb));
 const VkDeviceSize H=64<<20, T=65536; VkDeviceMemory heap; VkBuffer hb=mkbuf(H,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,0,&heap); uint8_t *up,*rb; VkBuffer ub=mkbuf(H,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,(void**)&up,0), rbuf=mkbuf(H,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,(void**)&rb,0);
 VkBuffer sb; VkBufferCreateInfo sc={VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.flags=VK_BUFFER_CREATE_SPARSE_BINDING_BIT|VK_BUFFER_CREATE_SPARSE_RESIDENCY_BIT,.size=16<<20,.usage=VK_BUFFER_USAGE_TRANSFER_SRC_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT|VK_BUFFER_USAGE_STORAGE_BUFFER_BIT}; CK(CreateBuffer(dev,&sc,0,&sb));

 // burst: many alternating mapping updates with little between them, then a fill that must complete. argv[5]: 1 = uncompressed ones are shader-writable
 int wr=c>5?atoi(v[5]):1; enum{NI=64}; VkImage im[NI]; VkSparseImageMemoryRequirements sr[NI]; VkMemoryRequirements mr[NI];
 for(int i=0;i<NI;i++){int bc=i&1; VkImageCreateInfo ii={VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,.flags=VK_IMAGE_CREATE_SPARSE_BINDING_BIT|VK_IMAGE_CREATE_SPARSE_RESIDENCY_BIT|VK_IMAGE_CREATE_SPARSE_ALIASED_BIT|VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT,.imageType=VK_IMAGE_TYPE_2D,.format=bc?VK_FORMAT_BC7_UNORM_BLOCK:VK_FORMAT_R8G8B8A8_UNORM,.extent={64,64,1},.mipLevels=7,.arrayLayers=1,.samples=1,.usage=((!bc&&wr)?VK_IMAGE_USAGE_TRANSFER_DST_BIT:0)|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_SAMPLED_BIT}; CK(CreateImage(dev,&ii,0,&im[i])); GetImageMemoryRequirements(dev,im[i],&mr[i]); uint32_t sn=1; GetImageSparseMemoryRequirements(dev,im[i],&sn,&sr[i]); }
 VkCommandBufferBeginInfo bi={VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,.flags=VK_COMMAND_BUFFER_USAGE_SIMULTANEOUS_USE_BIT}; CK(BeginCommandBuffer(cb[0],&bi)); CmdFillBuffer(cb[0],rbuf,0,65536,0x5555); CK(EndCommandBuffer(cb[0])); VkSubmitInfo si={VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=cb};
 for(int r=0;r<rounds;r++){ for(int j=0;j<20;j++){ int i=rand()%NI; int what=rand()%4;
   if(what==0){VkSparseMemoryBind bb={(rand()%200)*T,T,heap,(rand()%900)*T,0}; if(rand()%3==0){bb.memory=0;bb.memoryOffset=0;} VkSparseBufferMemoryBindInfo bbi={sb,1,&bb}; VkBindSparseInfo b2={VK_STRUCTURE_TYPE_BIND_SPARSE_INFO,.bufferBindCount=1,.pBufferBinds=&bbi}; CK(QueueBindSparse(q,1,&b2,0));}
   else {VkSparseMemoryBind ob={0,mr[i].size,rand()%4?heap:0,0,0}; if(ob.memory)ob.memoryOffset=(rand()%800)*T; VkSparseImageOpaqueMemoryBindInfo obi={im[i],1,&ob}; VkBindSparseInfo bs={VK_STRUCTURE_TYPE_BIND_SPARSE_INFO,.imageOpaqueBindCount=1,.pImageOpaqueBinds=&obi}; CK(QueueBindSparse(q,1,&bs,0));}
   if(rand()%8==0)CK(QueueSubmit(q,1,&si,0)); }
  CK(QueueSubmit(q,1,&si,0)); VkResult vr=QueueWaitIdle(q); if(vr){printf("round %d: queue failed %d\n",r,vr);return 1;} }
 puts("burst ok"); return 0; }

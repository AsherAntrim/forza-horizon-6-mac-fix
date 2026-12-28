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
 struct{VkFormat f;int bs,bw;const char*n;} fm[]={{VK_FORMAT_BC1_RGBA_UNORM_BLOCK,8,4,"BC1"},{VK_FORMAT_BC3_UNORM_BLOCK,16,4,"BC3"},{VK_FORMAT_BC4_UNORM_BLOCK,8,4,"BC4"},{VK_FORMAT_BC5_UNORM_BLOCK,16,4,"BC5"},{VK_FORMAT_BC6H_UFLOAT_BLOCK,16,4,"BC6H"},{VK_FORMAT_BC7_SRGB_BLOCK,16,4,"BC7"},{VK_FORMAT_R8G8B8A8_UNORM,4,1,"RGBA8"}};
 int bad=0,badby[7]={0},tot[7]={0};
 for(int r=0;r<rounds;r++){ int k=rand()%7; int lw=2+rand()%9, lh=2+rand()%9; if(abs(lw-lh)>2)lh=lw; uint32_t w=1u<<lw,h=1u<<lh; int mips=(lw>lh?lw:lh)+1; int layers=rand()%3==0?6:1; if(lw>=10)layers=1;
  VkImageCreateInfo ii={VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,.flags=VK_IMAGE_CREATE_SPARSE_BINDING_BIT|VK_IMAGE_CREATE_SPARSE_RESIDENCY_BIT|VK_IMAGE_CREATE_SPARSE_ALIASED_BIT|VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT|(layers==6&&w==h?VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT:0),.imageType=VK_IMAGE_TYPE_2D,.format=fm[k].f,.extent={w,h,1},.mipLevels=mips,.arrayLayers=layers,.samples=1,.usage=VK_IMAGE_USAGE_TRANSFER_SRC_BIT|(getenv("NODST")?0:VK_IMAGE_USAGE_TRANSFER_DST_BIT)|VK_IMAGE_USAGE_SAMPLED_BIT};
  VkImage im; CK(CreateImage(dev,&ii,0,&im)); VkMemoryRequirements mr; GetImageMemoryRequirements(dev,im,&mr); uint32_t sn=1; VkSparseImageMemoryRequirements sr; GetImageSparseMemoryRequirements(dev,im,&sn,&sr);
  if(mr.size>H/2){DestroyImage(dev,im,0);continue;}
  VkExtent3D g=sr.formatProperties.imageGranularity; VkDeviceSize off=(rand()%((H-mr.size)/T+1))*T; static VkSparseImageMemoryBind ib[8192]; int ni=0;
  for(int a=0;a<layers;a++)for(uint32_t m=0;m<sr.imageMipTailFirstLod&&m<mips;m++){uint32_t mw=w>>m?w>>m:1,mh=h>>m?h>>m:1; for(uint32_t y=0;y<mh;y+=g.height)for(uint32_t x=0;x<mw;x+=g.width){ib[ni++]=(VkSparseImageMemoryBind){{1,m,a},{x,y,0},{mw-x<g.width?mw-x:g.width,mh-y<g.height?mh-y:g.height,1},heap,off,0}; off+=T;}}
  VkSparseMemoryBind ob[6]; int no=0; if(sr.imageMipTailFirstLod<mips)for(int a=0;a<layers;a++){ob[no++]=(VkSparseMemoryBind){sr.imageMipTailOffset+a*sr.imageMipTailStride,sr.imageMipTailSize,heap,off,0}; off+=sr.imageMipTailSize;}
  if(off>H){DestroyImage(dev,im,0);continue;}
  // fill the heap with 0xAB first; copy after binding
  VkCommandBufferBeginInfo bi={VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}; CK(BeginCommandBuffer(cb[0],&bi)); CmdFillBuffer(cb[0],hb,0,H,0xABABABAB); CK(EndCommandBuffer(cb[0])); VkSubmitInfo si={VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=cb}; CK(QueueSubmit(q,1,&si,0)); if(wait)QueueWaitIdle(q);
  VkSparseMemoryBind bb={(rand()%200)*T,T,rand()%2?heap:0,0,0}; if(!bb.memory)bb.memoryOffset=0; VkSparseBufferMemoryBindInfo bbi={sb,1,&bb}; VkSparseImageMemoryBindInfo ibi={im,ni,ib}; VkSparseImageOpaqueMemoryBindInfo obi={im,no,ob};
  VkBindSparseInfo bs={VK_STRUCTURE_TYPE_BIND_SPARSE_INFO,.imageBindCount=ni?1:0,.pImageBinds=&ibi,.imageOpaqueBindCount=no?1:0,.pImageOpaqueBinds=&obi}; VkBindSparseInfo b2={VK_STRUCTURE_TYPE_BIND_SPARSE_INFO,.bufferBindCount=1,.pBufferBinds=&bbi};
  if(rand()%2)CK(QueueBindSparse(q,1,&b2,0)); CK(QueueBindSparse(q,1,&bs,0)); if(rand()%2)CK(QueueBindSparse(q,1,&b2,0));
  static VkBufferImageCopy rg[128]; int nr=0; VkDeviceSize o=0; for(int m=0;m<mips;m++)for(int a=0;a<layers;a++){uint32_t mw=w>>m?w>>m:1,mh=h>>m?h>>m:1; rg[nr++]=(VkBufferImageCopy){o,0,0,{1,m,a,1},{0,0,0},{mw,mh,1}}; o+=(VkDeviceSize)((mw+fm[k].bw-1)/fm[k].bw)*((mh+fm[k].bw-1)/fm[k].bw)*fm[k].bs; o=(o+15)&~15ull;}
  for(VkDeviceSize i=0;i<o;i+=4)*(uint32_t*)(up+i)=(uint32_t)(i*2654435761u)^r; memset(rb,0,o);
  CK(BeginCommandBuffer(cb[1],&bi)); VkImageMemoryBarrier b={VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.newLayout=VK_IMAGE_LAYOUT_GENERAL,.image=im,.subresourceRange={1,0,mips,0,layers}}; CmdPipelineBarrier(cb[1],VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,0,0,0,1,&b); CmdCopyBufferToImage(cb[1],ub,im,VK_IMAGE_LAYOUT_GENERAL,nr,rg); b.oldLayout=VK_IMAGE_LAYOUT_GENERAL; b.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT; b.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT; CmdPipelineBarrier(cb[1],VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,0,0,0,1,&b); CmdCopyImageToBuffer(cb[1],im,VK_IMAGE_LAYOUT_GENERAL,rbuf,nr,rg); CK(EndCommandBuffer(cb[1])); si.pCommandBuffers=cb+1; CK(QueueSubmit(q,1,&si,0)); CK(QueueWaitIdle(q));
  tot[k]++; for(int i=0;i<nr;i++){VkDeviceSize e=(VkDeviceSize)((rg[i].imageExtent.width+fm[k].bw-1)/fm[k].bw)*((rg[i].imageExtent.height+fm[k].bw-1)/fm[k].bw)*fm[k].bs; if(memcmp(up+rg[i].bufferOffset,rb+rg[i].bufferOffset,e)){VkDeviceSize j=0,d=0; for(j=0;j<e;j++)d+=up[rg[i].bufferOffset+j]!=rb[rg[i].bufferOffset+j]; if(bad++<25)printf("round %d %s %ux%u mips %d layers %d tail@%u(gran %ux%u): mip %u layer %u wrong %llu/%llu bytes, first read %08x\n",r,fm[k].n,w,h,mips,layers,sr.imageMipTailFirstLod,g.width,g.height,rg[i].imageSubresource.mipLevel,rg[i].imageSubresource.baseArrayLayer,d,e,*(uint32_t*)(rb+rg[i].bufferOffset)); badby[k]++; break;}}
  DestroyImage(dev,im,0); }
 for(int i=0;i<7;i++)printf("%s: %d bad of %d\n",fm[i].n,badby[i],tot[i]); return bad!=0; }

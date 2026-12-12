#include <SDL2/SDL.h>
#include <SDL2/SDL_vulkan.h>
#include <vulkan/vulkan.h>
#include <iostream>
#include <vector>
#include <fstream>
#include <array>
#include "flg_scene_config.hpp"
#include "flg_mesh.hpp"
#include "flg_gltf_import.hpp"
#include <cstdlib>

void check(VkResult r,const char* m){ if(r!=VK_SUCCESS){ std::cerr<<m<<" "<<r<<std::endl; exit(1);} }
std::vector<char> readFile(const std::string& p){ std::ifstream f(p,std::ios::binary|std::ios::ate); size_t s=f.tellg(); std::vector<char> b(s); f.seekg(0); f.read(b.data(),s); return b; }
uint32_t findMem(VkPhysicalDevice ph,uint32_t fl,VkMemoryPropertyFlags pr){ VkPhysicalDeviceMemoryProperties mp; vkGetPhysicalDeviceMemoryProperties(ph,&mp); for(uint32_t i=0;i<mp.memoryTypeCount;i++) if((fl&(1<<i))&&(mp.memoryTypes[i].propertyFlags&pr)==pr) return i; exit(1); }

int main(int argc,char** argv){
 std::cout<<"FLG-OS LIVE VULKAN GAME RUNTIME - EVERYTHING\n";
 SDL_Init(SDL_INIT_VIDEO);
 SDL_Window* window=SDL_CreateWindow("FLG-OS | Vulkan Game Forge - EVERYTHING", SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,1280,720, SDL_WINDOW_VULKAN|SDL_WINDOW_SHOWN|SDL_WINDOW_RESIZABLE);
 unsigned int sdlExtCount=0; SDL_Vulkan_GetInstanceExtensions(window,&sdlExtCount,nullptr); std::vector<const char*> sdlExts(sdlExtCount); SDL_Vulkan_GetInstanceExtensions(window,&sdlExtCount,sdlExts.data());
 VkInstanceCreateInfo inst{}; inst.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO; inst.enabledExtensionCount=sdlExtCount; inst.ppEnabledExtensionNames=sdlExts.data(); VkInstance instance; check(vkCreateInstance(&inst,nullptr,&instance),"instance");
 VkSurfaceKHR surface; SDL_Vulkan_CreateSurface(window,instance,&surface);
 uint32_t pdCount=0; vkEnumeratePhysicalDevices(instance,&pdCount,nullptr); std::vector<VkPhysicalDevice> pds(pdCount); vkEnumeratePhysicalDevices(instance,&pdCount,pds.data()); VkPhysicalDevice phys=pds[0];
 VkPhysicalDeviceProperties props; vkGetPhysicalDeviceProperties(phys,&props); std::cout<<"GPU: "<<props.deviceName<<std::endl;
 uint32_t qCount=0; vkGetPhysicalDeviceQueueFamilyProperties(phys,&qCount,nullptr); std::vector<VkQueueFamilyProperties> qProps(qCount); vkGetPhysicalDeviceQueueFamilyProperties(phys,&qCount,qProps.data());
 uint32_t gQ=0; for(uint32_t i=0;i<qCount;i++) if(qProps[i].queueFlags&VK_QUEUE_GRAPHICS_BIT){ VkBool32 pr=false; vkGetPhysicalDeviceSurfaceSupportKHR(phys,i,surface,&pr); if(pr){gQ=i;break;}}
 float prio=1; VkDeviceQueueCreateInfo qInfo{}; qInfo.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO; qInfo.queueFamilyIndex=gQ; qInfo.queueCount=1; qInfo.pQueuePriorities=&prio;
 const char* devExt[]={VK_KHR_SWAPCHAIN_EXTENSION_NAME}; VkDeviceCreateInfo dInfo{}; dInfo.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO; dInfo.queueCreateInfoCount=1; dInfo.pQueueCreateInfos=&qInfo; dInfo.enabledExtensionCount=1; dInfo.ppEnabledExtensionNames=devExt;
 VkDevice device; check(vkCreateDevice(phys,&dInfo,nullptr,&device),"device"); VkQueue queue; vkGetDeviceQueue(device,gQ,0,&queue);
 VkSurfaceCapabilitiesKHR caps; vkGetPhysicalDeviceSurfaceCapabilitiesKHR(phys,surface,&caps); uint32_t fCount; vkGetPhysicalDeviceSurfaceFormatsKHR(phys,surface,&fCount,nullptr); std::vector<VkSurfaceFormatKHR> fmts(fCount); vkGetPhysicalDeviceSurfaceFormatsKHR(phys,surface,&fCount,fmts.data()); VkSurfaceFormatKHR sFormat=fmts[0]; for(auto &f:fmts) if(f.format==VK_FORMAT_B8G8R8A8_SRGB) sFormat=f;
 VkExtent2D extent=caps.currentExtent; if(extent.width==UINT32_MAX){extent.width=1280;extent.height=720;} uint32_t imgCount=caps.minImageCount+1; if(caps.maxImageCount>0&&imgCount>caps.maxImageCount) imgCount=caps.maxImageCount;
 VkSwapchainCreateInfoKHR sw{}; sw.sType=VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR; sw.surface=surface; sw.minImageCount=imgCount; sw.imageFormat=sFormat.format; sw.imageColorSpace=sFormat.colorSpace; sw.imageExtent=extent; sw.imageArrayLayers=1; sw.imageUsage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT; sw.imageSharingMode=VK_SHARING_MODE_EXCLUSIVE; sw.preTransform=caps.currentTransform; sw.compositeAlpha=VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR; sw.presentMode=VK_PRESENT_MODE_FIFO_KHR; sw.clipped=VK_TRUE;
 VkSwapchainKHR swapchain; check(vkCreateSwapchainKHR(device,&sw,nullptr,&swapchain),"swapchain");
 uint32_t swCount=0; vkGetSwapchainImagesKHR(device,swapchain,&swCount,nullptr); std::vector<VkImage> swImages(swCount); vkGetSwapchainImagesKHR(device,swapchain,&swCount,swImages.data()); std::vector<VkImageView> swViews(swCount); for(uint32_t i=0;i<swCount;i++){ VkImageViewCreateInfo iv{}; iv.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO; iv.image=swImages[i]; iv.viewType=VK_IMAGE_VIEW_TYPE_2D; iv.format=sFormat.format; iv.subresourceRange.aspectMask=VK_IMAGE_ASPECT_COLOR_BIT; iv.subresourceRange.levelCount=1; iv.subresourceRange.layerCount=1; check(vkCreateImageView(device,&iv,nullptr,&swViews[i]),"view"); }
 VkFormat depthFormat=VK_FORMAT_D32_SFLOAT; VkImage dImg; VkDeviceMemory dMem; VkImageView dView; { VkImageCreateInfo ii{}; ii.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO; ii.imageType=VK_IMAGE_TYPE_2D; ii.format=depthFormat; ii.extent={extent.width,extent.height,1}; ii.mipLevels=1; ii.arrayLayers=1; ii.samples=VK_SAMPLE_COUNT_1_BIT; ii.tiling=VK_IMAGE_TILING_OPTIMAL; ii.usage=VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT; check(vkCreateImage(device,&ii,nullptr,&dImg),"dImg"); VkMemoryRequirements rq; vkGetImageMemoryRequirements(device,dImg,&rq); VkMemoryAllocateInfo al{}; al.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO; al.allocationSize=rq.size; al.memoryTypeIndex=findMem(phys,rq.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT); check(vkAllocateMemory(device,&al,nullptr,&dMem),"dMem"); vkBindImageMemory(device,dImg,dMem,0); VkImageViewCreateInfo vi{}; vi.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO; vi.image=dImg; vi.viewType=VK_IMAGE_VIEW_TYPE_2D; vi.format=depthFormat; vi.subresourceRange.aspectMask=VK_IMAGE_ASPECT_DEPTH_BIT; vi.subresourceRange.levelCount=1; vi.subresourceRange.layerCount=1; check(vkCreateImageView(device,&vi,nullptr,&dView),"dView"); }
 VkRenderPass rp; { VkAttachmentDescription cA{}; cA.format=sFormat.format; cA.samples=VK_SAMPLE_COUNT_1_BIT; cA.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR; cA.storeOp=VK_ATTACHMENT_STORE_OP_STORE; cA.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED; cA.finalLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR; VkAttachmentDescription dA{}; dA.format=depthFormat; dA.samples=VK_SAMPLE_COUNT_1_BIT; dA.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR; dA.storeOp=VK_ATTACHMENT_STORE_OP_DONT_CARE; dA.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED; dA.finalLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL; VkAttachmentReference cR{0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL}; VkAttachmentReference dR{1,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL}; VkSubpassDescription sub{}; sub.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS; sub.colorAttachmentCount=1; sub.pColorAttachments=&cR; sub.pDepthStencilAttachment=&dR; VkSubpassDependency dep{}; dep.srcSubpass=VK_SUBPASS_EXTERNAL; dep.dstSubpass=0; dep.srcStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT; dep.dstStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT; dep.dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT; std::array<VkAttachmentDescription,2> at={cA,dA}; VkRenderPassCreateInfo rpi{}; rpi.sType=VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO; rpi.attachmentCount=2; rpi.pAttachments=at.data(); rpi.subpassCount=1; rpi.pSubpasses=&sub; rpi.dependencyCount=1; rpi.pDependencies=&dep; check(vkCreateRenderPass(device,&rpi,nullptr,&rp),"rp"); }
 std::vector<VkFramebuffer> fbs(swCount); for(uint32_t i=0;i<swCount;i++){ std::array<VkImageView,2> vs={swViews[i],dView}; VkFramebufferCreateInfo fbi{}; fbi.sType=VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO; fbi.renderPass=rp; fbi.attachmentCount=2; fbi.pAttachments=vs.data(); fbi.width=extent.width; fbi.height=extent.height; fbi.layers=1; check(vkCreateFramebuffer(device,&fbi,nullptr,&fbs[i]),"fb"); }

 // build ONE big mesh from all objects - type switch
 std::vector<Vertex> allV; std::vector<uint32_t> allI;
 for(int oi=0;false && oi<FLG_SCENE_OBJECT_COUNT;oi++){
  auto &o=FLG_SCENE_OBJECTS[oi];
  Mesh m;
  if(o.type==0) m=GenCube();
  else if(o.type==1) m=GenPlane();
  else if(o.type==2) m=GenSphere(16);
  else if(o.type==3) m=GenCylinder(16);
  else if(o.type==4){ if(o.scale[1]>o.scale[2]){ m=GenTorus(0.5f,0.11f,24); for(auto &v:m.v){ std::swap(v.py,v.pz); std::swap(v.ny,v.nz); } std::vector<uint32_t> ni; for(size_t k=0;k+2<m.i.size();k+=3){ auto &a=m.v[m.i[k]],&b=m.v[m.i[k+1]],&c=m.v[m.i[k+2]]; float cx=(a.px+b.px+c.px)/3.f, cy=(a.py+b.py+c.py)/3.f; if(!(cx>0.12f && cy>-0.02f && cy<0.35f)){ ni.push_back(m.i[k]); ni.push_back(m.i[k+1]); ni.push_back(m.i[k+2]); } } m.i=ni; } else m=GenTorus(0.5f,0.18f,16); }
  else if(o.type==5) m=LoadOBJ("build23/meshes/custom.obj");
  else m=GenCube();
  uint32_t base=allV.size();
  for(auto &v:m.v){
   // apply scale, rot, pos on CPU
   float x=v.px*o.scale[0], y=v.py*o.scale[1], z=v.pz*o.scale[2];
   float ay=o.rotation[1], az=o.rotation[2];
   float cy=cosf(ay), sy=sinf(ay), cz=cosf(az), sz=sinf(az);
   float nx=x*cy + z*sy; float nz=-x*sy + z*cy; x=nx; z=nz;
   float nx2=x*cz - y*sz; float ny2=x*sz + y*cz; x=nx2; y=ny2;
   x+=o.position[0]; y+=o.position[1]; z+=o.position[2];
   allV.push_back({x,y,z, v.nx,v.ny,v.nz, o.color[0],o.color[1],o.color[2]});
  }
  for(auto idx:m.i) allI.push_back(base+idx);
 }
 
 // BUILD25: import real Blender GLB into the Vulkan mesh arrays.
 {
  const char* home = std::getenv("HOME");
  std::string defaultPath =
      std::string(home ? home : ".") +
      "/blender-addons/FLG-PIPE-STUDIO/builds/REAL_GLB_20261205_055948/FLG_Industrial_Test.glb";

  std::string glbPath = argc > 1 ? argv[1] : defaultPath;
  Mesh imported;
  std::string importError;

  std::cout << "BUILD25 GLB INPUT: " << glbPath << std::endl;

  if(!FLGGLTF::load(glbPath.c_str(), imported, importError)) {
      std::cerr << "BUILD25 GLB IMPORT FAILED: "
                << importError << std::endl;
      return 20;
  }

  if(imported.v.empty() || imported.i.empty() ||
     imported.i.size() % 3 != 0) {
      std::cerr << "BUILD25 GLB INVALID MESH DATA" << std::endl;
      return 21;
  }

  uint32_t base = static_cast<uint32_t>(allV.size());

  // Center and scale the imported scene for the existing camera.
  float minX=imported.v[0].px, maxX=minX;
  float minY=imported.v[0].py, maxY=minY;
  float minZ=imported.v[0].pz, maxZ=minZ;

  for(const auto& v : imported.v) {
      minX=std::min(minX,v.px); maxX=std::max(maxX,v.px);
      minY=std::min(minY,v.py); maxY=std::max(maxY,v.py);
      minZ=std::min(minZ,v.pz); maxZ=std::max(maxZ,v.pz);
  }

  const float scale = 0.22f;
  const float cx = (minX+maxX)*0.5f;
  const float cy = (minY+maxY)*0.5f;
  const float cz = (minZ+maxZ)*0.5f;

  for(const auto& v : imported.v) {
      Vertex out = v;
      out.px = (v.px-cx)*scale;
      out.py = (v.py-cy)*scale + 1.0f;
      out.pz = (v.pz-cz)*scale;

      allV.push_back(out);
  }

  for(uint32_t idx : imported.i) {
      if(idx >= imported.v.size()) {
          std::cerr << "BUILD25 GLB INDEX OUT OF RANGE" << std::endl;
          return 22;
      }
      allI.push_back(base+idx);
  }

  std::cout << "BUILD25 GLB IMPORT: PASS" << std::endl;
  std::cout << "BUILD25 IMPORTED VERTICES: "
            << imported.v.size() << std::endl;
  std::cout << "BUILD25 IMPORTED INDICES: "
            << imported.i.size() << std::endl;
  std::cout << "BUILD25 IMPORTED TRIANGLES: "
            << imported.i.size()/3 << std::endl;
  std::cout << "BUILD25 MODEL SCALE: " << scale << std::endl;
  std::cout << "BUILD25 MODEL CENTER: 0, 1, 0" << std::endl;
 }


std::cout<<"Verts "<<allV.size()<<" Indices "<<allI.size()<<std::endl;

 VkBuffer vBuf,iBuf; VkDeviceMemory vMem,iMem;
 { VkBufferCreateInfo bi{}; bi.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO; bi.size=allV.size()*sizeof(Vertex); bi.usage=VK_BUFFER_USAGE_VERTEX_BUFFER_BIT; bi.sharingMode=VK_SHARING_MODE_EXCLUSIVE; check(vkCreateBuffer(device,&bi,nullptr,&vBuf),"vBuf"); VkMemoryRequirements rq; vkGetBufferMemoryRequirements(device,vBuf,&rq); VkMemoryAllocateInfo al{}; al.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO; al.allocationSize=rq.size; al.memoryTypeIndex=findMem(phys,rq.memoryTypeBits,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT); check(vkAllocateMemory(device,&al,nullptr,&vMem),"vMem"); vkBindBufferMemory(device,vBuf,vMem,0); void* p; vkMapMemory(device,vMem,0,bi.size,0,&p); memcpy(p,allV.data(),bi.size); vkUnmapMemory(device,vMem); }
 { VkBufferCreateInfo bi{}; bi.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO; bi.size=allI.size()*sizeof(uint32_t); bi.usage=VK_BUFFER_USAGE_INDEX_BUFFER_BIT; bi.sharingMode=VK_SHARING_MODE_EXCLUSIVE; check(vkCreateBuffer(device,&bi,nullptr,&iBuf),"iBuf"); VkMemoryRequirements rq; vkGetBufferMemoryRequirements(device,iBuf,&rq); VkMemoryAllocateInfo al{}; al.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO; al.allocationSize=rq.size; al.memoryTypeIndex=findMem(phys,rq.memoryTypeBits,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT); check(vkAllocateMemory(device,&al,nullptr,&iMem),"iMem"); vkBindBufferMemory(device,iBuf,iMem,0); void* p; vkMapMemory(device,iMem,0,bi.size,0,&p); memcpy(p,allI.data(),bi.size); vkUnmapMemory(device,iMem); }

 auto vCode=readFile("build23/shaders/flg_factory.vert.spv"); auto fCode=readFile("build23/shaders/flg_live.frag.spv");
 VkShaderModule vMod,fMod; { VkShaderModuleCreateInfo ci{}; ci.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO; ci.codeSize=vCode.size(); ci.pCode=reinterpret_cast<const uint32_t*>(vCode.data()); check(vkCreateShaderModule(device,&ci,nullptr,&vMod),"vMod"); ci.codeSize=fCode.size(); ci.pCode=reinterpret_cast<const uint32_t*>(fCode.data()); check(vkCreateShaderModule(device,&ci,nullptr,&fMod),"fMod"); }
 VkPipelineLayout pl; { VkPipelineLayoutCreateInfo ci{}; ci.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO; check(vkCreatePipelineLayout(device,&ci,nullptr,&pl),"pl"); }
 VkPipeline pipe; {
  VkPipelineShaderStageCreateInfo vs{}; vs.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO; vs.stage=VK_SHADER_STAGE_VERTEX_BIT; vs.module=vMod; vs.pName="main"; VkPipelineShaderStageCreateInfo fs{}; fs.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO; fs.stage=VK_SHADER_STAGE_FRAGMENT_BIT; fs.module=fMod; fs.pName="main"; VkPipelineShaderStageCreateInfo st[]={vs,fs};
  VkVertexInputBindingDescription bind{}; bind.binding=0; bind.stride=sizeof(Vertex); bind.inputRate=VK_VERTEX_INPUT_RATE_VERTEX;
  VkVertexInputAttributeDescription attr[3]; attr[0]={0,0,VK_FORMAT_R32G32B32_SFLOAT,0}; attr[1]={1,0,VK_FORMAT_R32G32B32_SFLOAT,12}; attr[2]={2,0,VK_FORMAT_R32G32B32_SFLOAT,24};
  VkPipelineVertexInputStateCreateInfo vi{}; vi.sType=VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO; vi.vertexBindingDescriptionCount=1; vi.pVertexBindingDescriptions=&bind; vi.vertexAttributeDescriptionCount=3; vi.pVertexAttributeDescriptions=attr;
  VkPipelineInputAssemblyStateCreateInfo ia{}; ia.sType=VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO; ia.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
  VkViewport vp{0,0,(float)extent.width,(float)extent.height,0,1}; VkRect2D sc{{0,0},extent}; VkPipelineViewportStateCreateInfo vpS{}; vpS.sType=VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO; vpS.viewportCount=1; vpS.pViewports=&vp; vpS.scissorCount=1; vpS.pScissors=&sc;
  VkPipelineRasterizationStateCreateInfo rs{}; rs.sType=VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO; rs.polygonMode=VK_POLYGON_MODE_FILL; rs.cullMode=VK_CULL_MODE_NONE; rs.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE; rs.lineWidth=1;
  VkPipelineMultisampleStateCreateInfo ms{}; ms.sType=VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO; ms.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT;
  VkPipelineDepthStencilStateCreateInfo ds{}; ds.sType=VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO; ds.depthTestEnable=VK_TRUE; ds.depthWriteEnable=VK_TRUE; ds.depthCompareOp=VK_COMPARE_OP_LESS;
  VkPipelineColorBlendAttachmentState cbA{}; cbA.colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT|VK_COLOR_COMPONENT_A_BIT; VkPipelineColorBlendStateCreateInfo cb{}; cb.sType=VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO; cb.attachmentCount=1; cb.pAttachments=&cbA;
  VkGraphicsPipelineCreateInfo gpi{}; gpi.sType=VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO; gpi.stageCount=2; gpi.pStages=st; gpi.pVertexInputState=&vi; gpi.pInputAssemblyState=&ia; gpi.pViewportState=&vpS; gpi.pRasterizationState=&rs; gpi.pMultisampleState=&ms; gpi.pDepthStencilState=&ds; gpi.pColorBlendState=&cb; gpi.layout=pl; gpi.renderPass=rp; gpi.subpass=0; check(vkCreateGraphicsPipelines(device,VK_NULL_HANDLE,1,&gpi,nullptr,&pipe),"pipe");
 }
 std::cout<<"FLG graphics pipeline: READY EVERYTHING - Verts "<<allV.size()<<std::endl; std::cout<<"Swapchain: "<<extent.width<<"x"<<extent.height<<std::endl;
 VkCommandPool pool; { VkCommandPoolCreateInfo ci{}; ci.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO; ci.queueFamilyIndex=gQ; ci.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT; check(vkCreateCommandPool(device,&ci,nullptr,&pool),"pool"); }
 std::vector<VkCommandBuffer> cmds(swCount); { VkCommandBufferAllocateInfo ai{}; ai.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO; ai.commandPool=pool; ai.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY; ai.commandBufferCount=swCount; check(vkAllocateCommandBuffers(device,&ai,cmds.data()),"cmds"); }
 std::vector<VkSemaphore> imgAv(swCount), rendDone(swCount); std::vector<VkFence> fences(swCount); for(uint32_t i=0;i<swCount;i++){ VkSemaphoreCreateInfo si{}; si.sType=VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO; vkCreateSemaphore(device,&si,nullptr,&imgAv[i]); vkCreateSemaphore(device,&si,nullptr,&rendDone[i]); VkFenceCreateInfo fi{}; fi.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO; fi.flags=VK_FENCE_CREATE_SIGNALED_BIT; vkCreateFence(device,&fi,nullptr,&fences[i]); }
 std::cout<<"Live FLG Vulkan window active. Close window to exit.\n";
 bool run=true; uint32_t fr=0; while(run){ SDL_Event e; while(SDL_PollEvent(&e)) if(e.type==SDL_QUIT) run=false; uint32_t idx; VkResult r=vkAcquireNextImageKHR(device,swapchain,UINT64_MAX,imgAv[fr%swCount],VK_NULL_HANDLE,&idx); if(r==VK_ERROR_OUT_OF_DATE_KHR) continue; check(r,"acq"); vkWaitForFences(device,1,&fences[idx],VK_TRUE,UINT64_MAX); vkResetFences(device,1,&fences[idx]); vkResetCommandBuffer(cmds[idx],0); VkCommandBufferBeginInfo bi{}; bi.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO; check(vkBeginCommandBuffer(cmds[idx],&bi),"begin"); VkClearValue cl[2]; cl[0].color={{0.015f,0.002f,0.008f,1}}; cl[1].depthStencil={1,0}; VkRenderPassBeginInfo rpb{}; rpb.sType=VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO; rpb.renderPass=rp; rpb.framebuffer=fbs[idx]; rpb.renderArea.extent=extent; rpb.clearValueCount=2; rpb.pClearValues=cl; vkCmdBeginRenderPass(cmds[idx],&rpb,VK_SUBPASS_CONTENTS_INLINE); vkCmdBindPipeline(cmds[idx],VK_PIPELINE_BIND_POINT_GRAPHICS,pipe); VkDeviceSize off=0; vkCmdBindVertexBuffers(cmds[idx],0,1,&vBuf,&off); vkCmdBindIndexBuffer(cmds[idx],iBuf,0,VK_INDEX_TYPE_UINT32); vkCmdDrawIndexed(cmds[idx],allI.size(),1,0,0,0); vkCmdEndRenderPass(cmds[idx]); check(vkEndCommandBuffer(cmds[idx]),"end"); VkPipelineStageFlags stage=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT; VkSubmitInfo sub{}; sub.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO; sub.waitSemaphoreCount=1; sub.pWaitSemaphores=&imgAv[fr%swCount]; sub.pWaitDstStageMask=&stage; sub.commandBufferCount=1; sub.pCommandBuffers=&cmds[idx]; sub.signalSemaphoreCount=1; sub.pSignalSemaphores=&rendDone[idx]; check(vkQueueSubmit(queue,1,&sub,fences[idx]),"sub"); VkPresentInfoKHR pr{}; pr.sType=VK_STRUCTURE_TYPE_PRESENT_INFO_KHR; pr.waitSemaphoreCount=1; pr.pWaitSemaphores=&rendDone[idx]; pr.swapchainCount=1; pr.pSwapchains=&swapchain; pr.pImageIndices=&idx; r=vkQueuePresentKHR(queue,&pr); if(r==VK_ERROR_OUT_OF_DATE_KHR||r==VK_SUBOPTIMAL_KHR) continue; check(r,"present"); vkQueueWaitIdle(queue); fr++; } vkDeviceWaitIdle(device); return 0;
}

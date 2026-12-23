#ifdef _WIN32
	#define _AMD64_
	#include <Superluminal/PerformanceAPI_capi.h>
	#include "libloaderapi.h"
#elif __APPLE__
	#define NO_SUPERLUMINAL
#endif
#include "rendererGlobals.h"
#include "VulkanIncludes/Vulkan_Includes.h"
PFN_vkSetDebugUtilsObjectNameEXT FP_vkSetDebugUtilsObjectNameEXT;
char scratchMemory[256];


std::span<char> GetScratchStringMemory()
{
    return scratchMemory;
}

void registerDebugUtilsFn(PFN_vkSetDebugUtilsObjectNameEXT ptr)
{
    FP_vkSetDebugUtilsObjectNameEXT = ptr;
}
void SetDebugObjectName(VkDevice device, VkObjectType type, char* name, uint64_t handle)
{
    VkDebugUtilsObjectNameInfoEXT DebugUtilsObjectNameInfo{};
    DebugUtilsObjectNameInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT;
    DebugUtilsObjectNameInfo.pNext = nullptr;
    DebugUtilsObjectNameInfo.objectType = type;
    DebugUtilsObjectNameInfo.objectHandle = handle;
    DebugUtilsObjectNameInfo.pObjectName = name;

    FP_vkSetDebugUtilsObjectNameEXT(device, &DebugUtilsObjectNameInfo);
}

void SetDebugObjectNameS(VkDevice device, VkObjectType type, std::string name, uint64_t handle)
{
    VkDebugUtilsObjectNameInfoEXT DebugUtilsObjectNameInfo{};
    DebugUtilsObjectNameInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT;
    DebugUtilsObjectNameInfo.pNext = nullptr;
    DebugUtilsObjectNameInfo.objectType = type;
    DebugUtilsObjectNameInfo.objectHandle = handle;
    DebugUtilsObjectNameInfo.pObjectName = name.c_str();

    FP_vkSetDebugUtilsObjectNameEXT(device, &DebugUtilsObjectNameInfo);
}



//PFN_vkTransitionImageLayoutEXT FP_vkTransitionImageLayoutEXT;
//
//void registerTransitionImagefn(PFN_vkTransitionImageLayoutEXT ptr)
//{
//    FP_vkTransitionImageLayoutEXT = ptr;
//}


///TODO JS: Probably a source of breakage for mac currently -- commented these out recently
//void vkTransitionImageLayout(VkDevice device, uint32_t transitionCount,
//    const VkHostImageLayoutTransitionInfoEXT* pTransitions)
//{
//    assert(FP_vkTransitionImageLayoutEXT != VK_NULL_HANDLE);
//    VK_CHECK(FP_vkTransitionImageLayoutEXT(device, transitionCount, pTransitions));
//}



PFN_vkCopyImageToMemoryEXT FP_vkCopyImageToMemoryEXT;

void registerCopyImageToMemoryFn(PFN_vkCopyImageToMemoryEXT ptr)
{
    FP_vkCopyImageToMemoryEXT = ptr;
}


void vkCopyImageToMemory(VkDevice device, void*targetHostPointer, VkImage sourceImage,
    VkExtent3D extent, uint32_t mipLevel, uint32_t baseArrayLayer, uint32_t mipCt, uint32_t layerCt)
{
    
    assert(FP_vkCopyImageToMemoryEXT != VK_NULL_HANDLE);
    VkImageSubresourceLayers subresource = {VK_IMAGE_ASPECT_COLOR_BIT,
        static_cast<uint32_t>(mipLevel),
        baseArrayLayer,
        layerCt};
    VkImageToMemoryCopyEXT region = {
        VK_STRUCTURE_TYPE_IMAGE_TO_MEMORY_COPY_EXT,
        VK_NULL_HANDLE,
        targetHostPointer,
        0,
        0,
        subresource,
        {0, 0},
        extent
    };
    VkCopyImageToMemoryInfoEXT info = {
        VK_STRUCTURE_TYPE_COPY_IMAGE_TO_MEMORY_INFO_EXT,
        VK_NULL_HANDLE,
        0, 
        sourceImage,
        VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL,
        1,
        &region
    };
    VK_CHECK(FP_vkCopyImageToMemoryEXT(device, &info));
}

#ifdef NO_SUPERLUMINAL
struct PerformanceAPI_Functions {}; //empty struct on unsupported platforms
#endif 
PerformanceAPI_Functions SuperluminalFns;
int PerformanceAPI_Load(const wchar_t* inPathToDLL, PerformanceAPI_Functions* outFunctions)
{
#ifndef NO_SUPERLUMINAL
    HMODULE module = LoadLibraryW(inPathToDLL);
    if (module == NULL)
        return 0;

    PerformanceAPI_GetAPI_Func getAPI = (PerformanceAPI_GetAPI_Func)((void*)GetProcAddress(module, "PerformanceAPI_GetAPI"));
    if (getAPI == NULL)
    {
        FreeLibrary(module);
        return 0;
    }

    if (getAPI(PERFORMANCEAPI_VERSION, outFunctions) == 0)
    {
        FreeLibrary(module);
        return 0;
    }

    return 1;
#else 
	return 0;
#endif 
}
void registerSuperluminal()
{
	#if defined(_DEBUG) && !defined(NO_SUPERLUMINAL)
    assert(PerformanceAPI_Load(L"./dll/PerformanceAPI.dll",&SuperluminalFns));
#endif
    // PerformanceAPI_GetAPI_Func
    // PerformanceAPI_LoadFrom(L"./dll/PerformanceAPI.dll",SuperluminalFns);
}

void superLuminalEnd()
{
	#if defined(_DEBUG) && !defined(NO_SUPERLUMINAL)
    SuperluminalFns.EndEvent();
#endif
}

void superLuminalAdd(const char* inID)
{
 
	#if defined(_DEBUG) && !defined(NO_SUPERLUMINAL)
   SuperluminalFns.BeginEvent(inID, NULL, PERFORMANCEAPI_MAKE_COLOR(128, 128, 255 ));
 #endif
}

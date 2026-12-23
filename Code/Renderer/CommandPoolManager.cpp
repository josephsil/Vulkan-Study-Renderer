#include "CommandPoolManager.h"

#include "RendererDeletionQueue.h"
#include "rendererGlobals.h"
#include "./VulkanIncludes/Vulkan_Includes.h"
#include "VkBootstrap.h" //TODO JS: dont love vkb being in multiple places
#include "MainRenderer/VulkanRendererInternals/RendererHelpers.h"


void createCommandPool(VkDevice device, uint32_t index, VkCommandPool* pool);
static QueueData QUEUES; //todo js, move, guard against vk null

//Kinda a stab at gauranteeing unique queue families for each of the queue queues ... Not sure if this is useful, may just revert to the previous iteraiton
uint32_t get_unused_queue(
    std::vector<VkQueueFamilyProperties> const& families, VkQueueFlags desired_flags,  std::vector<uint32_t>& alreadyUsed)
{
    uint32_t index = static_cast<uint32_t>(families.size() -1);
    for (uint32_t i = 0; i < static_cast<uint32_t>(families.size()); i++) {
        if (std::find(alreadyUsed.begin(), alreadyUsed.end(), i) != alreadyUsed.end())
        {
            continue;
        }
        if ((families[i].queueFlags & desired_flags) == desired_flags) {
            alreadyUsed.push_back(i);
                return i;
        }
    }
    return index;
}

void INIT_QUEUES(vkb::Device device)
{
        //Get queues -- the dedicated transfer queue will prevent this from running on many gpus
    std::vector<uint32_t> usedFamilies = {};
    auto& families = device.queue_families;
    auto graphicsQueueFamilyIndex = get_unused_queue(families, VK_QUEUE_GRAPHICS_BIT, usedFamilies);
    VkQueue graphicsQueue = VK_NULL_HANDLE;
    (vkGetDeviceQueue(device,graphicsQueueFamilyIndex, 0, &graphicsQueue));
   
    auto presentQueueFamilyIndex = get_unused_queue(families, VK_QUEUE_GRAPHICS_BIT, usedFamilies);
    VkQueue presentQueue = VK_NULL_HANDLE;
    (vkGetDeviceQueue(device,presentQueueFamilyIndex, 0, &presentQueue));
    
    VkQueue transferQueue = VK_NULL_HANDLE;
    
    auto transferqueueResult = device.get_dedicated_queue(vkb::QueueType::transfer);
    uint32_t transferQueueFamilyIndex = UINT32_MAX;
    if (!transferqueueResult)
    {
        printf("NO DEDICATED TRANSFER QUEUE \n");
        transferQueueFamilyIndex = get_unused_queue(families, VK_QUEUE_TRANSFER_BIT, usedFamilies);
        (vkGetDeviceQueue(device,transferQueueFamilyIndex, 0, &transferQueue));
    }
    else
    {
        transferQueue = transferqueueResult.value();
    }
//        assert(transferqueueResult ? transferqueueResult.value() != graphicsQueue : transferQueue != graphicsQueue);
    
    auto computeQueueFamilyIndex = get_unused_queue(families, VK_QUEUE_COMPUTE_BIT, usedFamilies);
    VkQueue computeQueue = VK_NULL_HANDLE;
    (vkGetDeviceQueue(device,computeQueueFamilyIndex, 0, &computeQueue));
    
    auto compute_ret = device.get_queue(vkb::QueueType::compute);


    QUEUES.graphicsQueue = graphicsQueue;
    QUEUES.graphicsQueueFamily = graphicsQueueFamilyIndex;
    QUEUES.presentQueue = presentQueue;
    QUEUES.presentQueueFamily = presentQueueFamilyIndex;

          
    QUEUES.transferQueue = transferQueue;
    QUEUES.transferQueueFamily = transferqueueResult ? device.get_dedicated_queue_index(vkb::QueueType::transfer).value() : transferQueueFamilyIndex;

    QUEUES.computeQueue =  computeQueue;
    QUEUES.computeQueueFamily = computeQueueFamilyIndex;
};

QueueData* GET_QUEUES()
{
    return &QUEUES;
}


CommandPoolManager::CommandPoolManager(vkb::Device vkbdevice, RendererDeletionQueue* deletionQueue)
{
    device = vkbdevice.device;
    this->deletionQueue = deletionQueue;
    MemoryArena::Initialize(&this->arena, 6000 * 10); //todo 
    createCommandPool(device, QUEUES.graphicsQueueFamily, &commandPool);
    createCommandPool(device, QUEUES.transferQueueFamily, &transferCommandPool);
}

CommandBufferData CommandPoolManager::beginSingleTimeCommands_transfer()
{
    return beginSingleTimeCommands(true);
}

CommandBufferData CommandPoolManager::beginSingleTimeCommands(
    bool useTransferPoolInsteadOfGraphicsPool)
{
    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandPool = useTransferPoolInsteadOfGraphicsPool ? transferCommandPool : commandPool;
    allocInfo.commandBufferCount = 1;

    VkCommandBuffer commandBuffer;
    vkAllocateCommandBuffers(device, &allocInfo, &commandBuffer);

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

    vkBeginCommandBuffer(commandBuffer, &beginInfo);

    VkFence outputFence;
    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;

    VK_CHECK(vkCreateFence(device, &fenceInfo, nullptr, &outputFence));
    SetDebugObjectNameS(device, VK_OBJECT_TYPE_FENCE, "begin single time commands fence", uint64_t(outputFence));


    SetDebugObjectNameS(device, VK_OBJECT_TYPE_COMMAND_BUFFER, "Unnamed command buffer from beginsingl;etime", (uint64_t)commandBuffer);
    CommandBufferData result = MemoryArena::Alloc<CommandBufferPoolQueue_T>(&arena);
    *result = {
        commandBuffer, useTransferPoolInsteadOfGraphicsPool ? transferCommandPool : commandPool,
        useTransferPoolInsteadOfGraphicsPool ? QUEUES.transferQueue : QUEUES.graphicsQueue, outputFence
    };
    return result;
}

void CommandPoolManager::endSingleTimeCommands(VkCommandBuffer buffer, VkFence fence)
{
    vkEndCommandBuffer(buffer);

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &buffer;

    QUEUES.transferQueueMutex.lock(); //todo js
        if (fence != VK_NULL_HANDLE)
    {vkWaitForFences(device, 1, &fence,VK_TRUE, SIZE_MAX);}
    vkQueueSubmit(QUEUES.transferQueue, 1, &submitInfo, fence);

    vkQueueWaitIdle(QUEUES.transferQueue);

    QUEUES.transferQueueMutex.unlock(); //todo js
    vkFreeCommandBuffers(device, transferCommandPool, 1, &buffer);
}

void CommandPoolManager::endSingleTimeCommands(CommandBufferData bufferAndPool, bool waitForFence)
{
    vkEndCommandBuffer(bufferAndPool->buffer);

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &bufferAndPool->buffer;

    QUEUES.graphicsQueueMutex.lock(); //todo js
    QUEUES.transferQueueMutex.lock(); //todo js


    vkQueueSubmit(bufferAndPool->queue, 1, &submitInfo, bufferAndPool->fence);

    if (waitForFence)
    {
        vkWaitForFences(device, 1, &bufferAndPool->fence,VK_TRUE, SIZE_MAX);
        vkResetFences(device, 1, &bufferAndPool->fence);
    }
    // vkQueueWaitIdle(bufferAndPool->queue);
    
    QUEUES.graphicsQueueMutex.unlock(); //todo js
    QUEUES.transferQueueMutex.unlock(); //todo js

    deletionQueue->push_backVk(deletionType::CommandBuffer, (uint64_t)bufferAndPool); //todo js sketchy
    deletionQueue->push_backVk(deletionType::Fence, (uint64_t)bufferAndPool->fence); //Wait for fence before freeing anything we allocated beforehand
    // vkFreeCommandBuffers(device, bufferAndPool->pool, 1, &bufferAndPool->buffer);
}

void createCommandPool(VkDevice device, uint32_t index, VkCommandPool* pool)
{
    VkCommandPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    poolInfo.queueFamilyIndex = index;

    VK_CHECK(vkCreateCommandPool(device, &poolInfo, nullptr, pool));
}


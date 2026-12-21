// SPDX-License-Identifier: MIT
#pragma once
#include <vulkan/vulkan_core.h>

static inline int nvmtl_unified(VkPhysicalDeviceType type)
{
    return type == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU;
}

/* Values match the host_visible argument of nvmtl_vk_buffer_create. */
enum { NVMTL_UMA_MAPPED = 4 };
static inline int nvmtl_buffer_placement(int integrated, int shared, int managed, int managed_sysmem)
{
    if (integrated && (shared || managed)) return NVMTL_UMA_MAPPED;
    if (shared) return 2;
    return managed && managed_sysmem;
}

static inline int nvmtl_use_vram(int integrated) { return !integrated; }
static inline uint64_t nvmtl_dedicated(int integrated, uint64_t heap) { return integrated ? 0 : heap; }

static inline uint64_t nvmtl_uma_budget(uint64_t ram, uint64_t heap)
{
    return ram && (!heap || ram / 2 < heap) ? ram / 2 : heap;
}

static inline int nvmtl_needs_sync(VkMemoryPropertyFlags flags)
{
    return (flags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) && !(flags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
}

/* Keep the first compatible type at equal rank. Internal staging buffers and
   imported pointers require coherence. Metal buffers can do cache maintenance. */
enum nvmtl_memory_use { NVMTL_PRIVATE, NVMTL_MAPPED, NVMTL_COHERENT, NVMTL_SYSMEM };
static inline int nvmtl_memory_type(const VkPhysicalDeviceMemoryProperties *p, uint32_t bits,
                                    int integrated, enum nvmtl_memory_use use)
{
    int best = -1, rank = -1;
    for (uint32_t i = 0; i < p->memoryTypeCount; ++i) {
        if (!(bits & (1u << i))) continue;
        VkMemoryPropertyFlags f = p->memoryTypes[i].propertyFlags;
        int local = !!(f & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        int visible = !!(f & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
        int coherent = !!(f & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        int cached = !!(f & VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
        int score;
        if (use == NVMTL_PRIVATE) {
            if (!local) continue;
            score = integrated && !visible;
        } else if (!integrated && use == NVMTL_SYSMEM) {
            if (local) continue;
            return (int)i;
        } else {
            if (!visible || ((!integrated || use == NVMTL_COHERENT) && !coherent)) continue;
            score = integrated ? 2 * cached + coherent : !local;
        }
        if (score > rank) { rank = score; best = (int)i; }
    }
    return best;
}

#pragma once
#include <vulkan/vulkan.h>
#include <stdint.h>
VkFormat pokopia_bc_target(VkFormat source,uint32_t *bytes_per_pixel);
int pokopia_bc_decode(VkFormat source,const uint8_t *blocks,uint32_t width,uint32_t height,uint8_t *pixels);

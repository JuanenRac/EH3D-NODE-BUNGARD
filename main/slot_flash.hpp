// =============================================================================
// EH3D-NODE-BUNGARD - main/slot_flash.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - main/slot_flash.hpp: the flash of the slot that a firmware image is written into. GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <cstdint>

#include "esp_ota_ops.h"
#include "esp_partition.h"

namespace eh3d {

// The other slot as core/ota_slot.hpp writes it. The handle is the one of esp_ota_begin with the size of the image, which erases the space first.
struct SlotFlash {
  esp_ota_handle_t handle;
  const esp_partition_t* partition;
  bool write(std::size_t offset, const std::uint8_t* data, std::size_t n) { return esp_ota_write_with_offset(handle, data, n, static_cast<std::uint32_t>(offset)) == ESP_OK; }
  bool erase_header() { return esp_partition_erase_range(partition, 0, partition->erase_size) == ESP_OK; }
};

}  // namespace eh3d

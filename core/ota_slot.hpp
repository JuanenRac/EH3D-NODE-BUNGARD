// =============================================================================
// EH3D-NODE-BUNGARD - core/ota_slot.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - core/ota_slot.hpp: how a received firmware image is written into the other slot, so that only an accepted one can ever be started. Pure: tested on a computer (tests/test_release.cpp). GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <cstdint>

namespace eh3d::ota {

// The size of an application slot in partitions.csv: the largest image every way of installing takes.
constexpr std::size_t kSlotBytes = 0x300000;

// The first bytes of the image (where the magic byte is) are held back and written only by commit(), after the signature has been judged: a refused upload, a cut one, a restart or a
// power cut in the middle leave a slot that no boot loader and no change of slot takes. A check that refuses the image after commit() erases that first sector again, unless keep().
// `Flash` has write(offset, data, size) and erase_header(), both answering whether they worked.
template <class Flash>
class SlotImage {
 public:
  static constexpr std::size_t kHeld = 16;

  explicit SlotImage(Flash& flash) : flash_(flash) {}
  SlotImage(const SlotImage&) = delete;
  SlotImage& operator=(const SlotImage&) = delete;
  ~SlotImage() {
    if (committed_ && !kept_) flash_.erase_header();
  }

  // The next bytes of the image, in the order they arrive.
  bool write(const std::uint8_t* data, std::size_t n) {
    std::size_t taken = 0;
    while (received_ < kHeld && taken < n) held_[received_++] = data[taken++];
    if (taken == n) return true;
    if (!flash_.write(received_, data + taken, n - taken)) return false;
    received_ += n - taken;
    return true;
  }
  // The image is accepted as far as its bytes go: it becomes complete in the slot.
  bool commit() {
    committed_ = true;
    return flash_.write(0, held_, received_ < kHeld ? received_ : kHeld);
  }
  void keep() { kept_ = true; }

 private:
  Flash& flash_;
  std::uint8_t held_[kHeld] = {};
  std::size_t received_ = 0;
  bool committed_ = false, kept_ = false;
};

}  // namespace eh3d::ota

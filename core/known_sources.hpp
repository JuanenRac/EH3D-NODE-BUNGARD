// =============================================================================
// EH3D-NODE-BUNGARD - core/known_sources.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - core/known_sources.hpp: the addresses a person has signed in from lately.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
//
// Wrong passwords are counted for the person as well as for the address, so that a guess against one account is slowed down wherever it comes from. The price is that anybody who can
// reach the panel can keep an account locked by sending wrong passwords for its name, and the panel is the only way to stop the machine over the network on a node with no program.
// An address the person signed in from within the last twelve hours is still let to try when the block is the person's own (the block of the address itself stays), so the owner at his
// usual address is not locked out by a stranger. Eight pairs are kept; the one remembered longest ago is forgotten for a new one. The clock is passed in, so it is tested without a network.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace eh3d::auth {

class KnownSources {
 public:
  static constexpr std::uint64_t kRememberMs = 12ULL * 3600ULL * 1000ULL;
  static constexpr std::size_t kPlaces = 8;

  // A right password from this address for this person.
  void remember(std::uint32_t person, std::uint32_t source, std::uint64_t now_ms) {
    if (source == 0) return;   // an address that could not be read is nobody in particular
    Slot* target = nullptr;
    for (Slot& slot : slots_) if (slot.used && slot.person == person && slot.source == source) { target = &slot; break; }
    if (target == nullptr) {
      for (Slot& slot : slots_) if (!slot.used) { target = &slot; break; }
    }
    if (target == nullptr) {
      target = &slots_[0];
      for (Slot& slot : slots_) if (slot.at_ms < target->at_ms) target = &slot;
    }
    target->used = true;
    target->person = person;
    target->source = source;
    target->at_ms = now_ms;
  }

  // Did this person sign in from this address lately?
  bool knows(std::uint32_t person, std::uint32_t source, std::uint64_t now_ms) const {
    if (source == 0) return false;
    for (const Slot& slot : slots_)
      if (slot.used && slot.person == person && slot.source == source) return now_ms >= slot.at_ms && now_ms - slot.at_ms <= kRememberMs;
    return false;
  }

 private:
  struct Slot {
    bool used = false;
    std::uint32_t person = 0, source = 0;
    std::uint64_t at_ms = 0;
  };
  std::array<Slot, kPlaces> slots_{};
};

}  // namespace eh3d::auth

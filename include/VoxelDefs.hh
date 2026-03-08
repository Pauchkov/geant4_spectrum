#pragma once
#include "globals.hh"
#include <cstddef>

namespace Voxels {
  static constexpr int NX = 50;
  static constexpr int NY = 50;
  static constexpr int NZ = 50;

  inline std::size_t Index(int i, int j, int k) {
    return static_cast<std::size_t>((i*NY + j)*NZ + k);
  }
  inline std::size_t Size() { return static_cast<std::size_t>(NX*NY*NZ); }
}

#pragma once

#include "globals.hh"
#include "G4SystemOfUnits.hh"
#include <cstddef>

namespace ScreenPixels {
  inline int NY = 1;
  inline int NZ = 1;
  inline G4double Pitch = 2.0 * mm;
  inline G4double Side = 2.0 * mm;

  inline void Configure(int ny, int nz, G4double pitch, G4double side) {
    NY = (ny > 0) ? ny : 1;
    NZ = (nz > 0) ? nz : 1;
    Pitch = (pitch > 0.) ? pitch : 2.0 * mm;
    Side = (side > 0.) ? side : Pitch;
  }

  inline std::size_t Index(int iy, int iz) {
    return static_cast<std::size_t>(iy * NZ + iz);
  }

  inline std::size_t Size() {
    return static_cast<std::size_t>(NY * NZ);
  }
}

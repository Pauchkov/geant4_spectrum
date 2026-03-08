# Geant4 Spectrum

This project is a Geant4 neutron-transport simulation that produces spatial energy-deposition maps and ROOT data for outgoing-particle energy spectra.

## Required Software

- `CMake` 3.10 or newer
- A C++17 compiler (`g++`, `clang++`, or MSVC with C++17 support)
- `Geant4` with UI and visualization modules (`ui_all`, `vis_all`)
- `ROOT` (Core, Hist, Tree)
- A build tool supported by CMake (`make` or `ninja`)

## Optional Software

- `Qt5` (`Widgets`, `Core`, `Gui`) to build the `SpectrumQtGui` target
- `Python 3` + `matplotlib` to auto-generate heatmap PNG files from CSV output

## Build

### 1. Prepare environment

If Geant4/ROOT are installed in non-system paths, load their environments first:

```bash
source /path/to/geant4/bin/geant4.sh
source /path/to/root/bin/thisroot.sh
```

### 2. Configure

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
```

If CMake cannot find Geant4 or ROOT, pass explicit paths:

```bash
cmake -S . -B build \
  -DCMAKE_BUILD_TYPE=Release \
  -DGeant4_DIR=/path/to/Geant4/lib/cmake/Geant4 \
  -DROOT_DIR=/path/to/root/cmake
```

### 3. Compile

```bash
cmake --build build -j
```

## Build Outputs

- `build/SpectrumSim` (main simulation executable)
- `build/SpectrumQtGui` (only if Qt5 is found)

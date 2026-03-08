cmake_minimum_required(VERSION 3.10 FATAL_ERROR)
project(Geant4Spectrum)

# Use C++17 standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Export compile_commands.json for IDE indexers (Cursor, clangd, etc.)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Find Geant4 with all UI & Visualization modules
find_package(Geant4 REQUIRED ui_all vis_all)
# Find ROOT
find_package(ROOT REQUIRED)

# Include Geant4 settings (paths, definitions, libraries)
include(${Geant4_USE_FILE})

# Include project headers
include_directories(
    ${CMAKE_SOURCE_DIR}/include
)

# Collect all source and header files
file(GLOB sources
    ${CMAKE_SOURCE_DIR}/src/*.cc
)
file(GLOB headers
    ${CMAKE_SOURCE_DIR}/include/*.hh
)

# Define executable
add_executable(SpectrumSim ${sources} ${headers})

# Link against Geant4 and ROOT libraries
target_link_libraries(SpectrumSim
    ${Geant4_LIBRARIES}
    ROOT::Core
    ROOT::Hist
    ROOT::Tree
)

# -----------------------------------------------------------------------------
# Qt5 Widgets GUI (C++)
# -----------------------------------------------------------------------------
find_package(Qt5 COMPONENTS Widgets Core Gui QUIET)
if (Qt5Widgets_FOUND)
    add_executable(SpectrumQtGui src/QtGuiApp.cpp)
    set_target_properties(SpectrumQtGui PROPERTIES
        AUTOMOC ON
        AUTOUIC ON
        AUTORCC ON
    )
    target_link_libraries(SpectrumQtGui Qt5::Widgets Qt5::Gui Qt5::Core ROOT::Core ROOT::Hist)
    target_compile_features(SpectrumQtGui PRIVATE cxx_std_17)
else()
    message(STATUS "Qt5 Widgets not found – skipping SpectrumQtGui target")
endif()

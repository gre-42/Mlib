include(../../CMakeCommands.cmake)

my_add_library(
    NAME MlibNavigation
    RECURSIVE
    ADDITIONAL_FILES ""
    EXCLUDED_FILES ""
)

target_link_libraries(MlibNavigation
    PUBLIC
        MlibGeometry
        Recast
        Detour
        DebugUtils)

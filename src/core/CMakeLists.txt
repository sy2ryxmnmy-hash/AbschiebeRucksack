# ---------------------------------------------------------------------------
#  mtk_core — foundational library: platform detection, error handling, logging.
#  Every other module depends on this. It has no third-party dependencies.
# ---------------------------------------------------------------------------
add_library(mtk_core STATIC
    Logger.cpp
    MappedFile.cpp)

# Public headers live under include/mtk/core; consumers get them transitively.
target_link_libraries(mtk_core PUBLIC mtk_options)

# Namespaced alias so downstream code links `mtk::core` regardless of layout.
add_library(mtk::core ALIAS mtk_core)

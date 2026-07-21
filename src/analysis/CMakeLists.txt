# ---------------------------------------------------------------------------
#  mtk_analysis — string scanning, entropy, and (future) PE/ELF/Mach-O passes.
# ---------------------------------------------------------------------------
add_library(mtk_analysis STATIC
    StringScanner.cpp
    Entropy.cpp)

target_link_libraries(mtk_analysis PUBLIC mtk::core)
add_library(mtk::analysis ALIAS mtk_analysis)

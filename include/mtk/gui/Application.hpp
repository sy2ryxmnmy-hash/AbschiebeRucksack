/**
 * @file Application.hpp
 * @brief Top-level GUI application object for AbschiebeRucksack.
 *
 * Owns the window/render lifecycle (GLFW + OpenGL3 + Dear ImGui), the loaded
 * memory dump, and the results of the analysis passes. Heavy work (string and
 * entropy scanning) runs on a background worker thread with a progress readout,
 * keeping the UI responsive on multi-gigabyte dumps.
 *
 * There are no global variables: all state lives inside one Application
 * instance created on the stack in main().
 *
 * @copyright MIT
 */
#ifndef MTK_GUI_APPLICATION_HPP
#define MTK_GUI_APPLICATION_HPP

#include "mtk/analysis/Entropy.hpp"
#include "mtk/analysis/StringScanner.hpp"
#include "mtk/core/Logger.hpp"
#include "mtk/core/MappedFile.hpp"
#include "mtk/gui/LogBufferSink.hpp"

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

struct GLFWwindow; // forward-declared to keep GLFW out of this header.

namespace mtk {

/**
 * @brief The application. Construct once, call run(), destruct.
 */
class Application {
public:
    Application();
    ~Application();

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    /**
     * @brief Create the window and run the render loop until the user quits.
     * @return Process exit code (0 on clean shutdown, non-zero on init failure).
     */
    int run();

private:
    // --- Lifecycle helpers ------------------------------------------------
    bool initWindow();   ///< Create GLFW window + GL context. false on failure.
    void initImGui();    ///< Set up the ImGui context, backends, and theme.
    void shutdown();     ///< Tear everything down in reverse order.

    // --- Per-frame rendering ----------------------------------------------
    void renderFrame();      ///< One full UI frame (all panels).
    void drawMenuBar();      ///< Top menu bar (File/View/Help).
    void drawToolbar();      ///< Icon/text toolbar under the menu.
    void drawStatusBar();    ///< Bottom status strip (path, size, progress).
    void drawFileInfoPanel();///< Loaded-file metadata.
    void drawStringsPanel(); ///< Sortable, filterable recovered-strings table.
    void drawEntropyPanel(); ///< Entropy heat-strip + histogram.
    void drawHexPanel();     ///< Interactive hex/ASCII viewer with go-to.
    void drawLogPanel();     ///< Live log with level colours and export.
    void drawAboutPopup();   ///< "About" modal.

    // --- Actions ----------------------------------------------------------
    void requestOpen(const std::string& path); ///< Kick off async load+scan.
    void joinWorker();                          ///< Block until worker finishes.
    void pushRecent(const std::string& path);   ///< Record a recently opened file.

    // --- Rendering context ------------------------------------------------
    GLFWwindow* m_window{nullptr};

    // --- Logging ----------------------------------------------------------
    std::shared_ptr<Logger>        m_logger;
    std::shared_ptr<LogBufferSink> m_logSink;

    // --- Loaded data (guarded by m_dataMutex) -----------------------------
    mutable std::mutex        m_dataMutex;
    MappedFile                m_file;
    std::vector<FoundString>  m_strings;
    std::vector<EntropyWindow>m_entropy;

    // --- Background worker + progress -------------------------------------
    std::thread        m_worker;
    std::atomic<bool>  m_loading{false};
    std::atomic<bool>  m_cancel{false};
    std::atomic<float> m_progress{0.0f}; ///< 0..1 scan progress.
    std::string        m_workerPathPending;

    // --- UI state ---------------------------------------------------------
    std::string  m_pathInput;                 ///< Open-path text box.
    std::string  m_statusText{"No file loaded."};
    char         m_stringFilter[128]{};       ///< Substring filter for strings.
    int          m_minStringLen{4};
    bool         m_scanAscii{true};
    bool         m_scanUtf16{true};
    std::uint64_t m_hexGoto{0};               ///< Requested hex scroll offset.
    bool         m_hexGotoPending{false};
    std::uint64_t m_selectedOffset{0};        ///< Highlighted byte in hex view.
    std::vector<std::string> m_recentFiles;

    // Panel visibility toggles (View menu).
    bool m_showFileInfo{true};
    bool m_showStrings{true};
    bool m_showEntropy{true};
    bool m_showHex{true};
    bool m_showLog{true};
    bool m_showAbout{false};
    bool m_firstFrame{true};                  ///< Drives initial window layout.
};

} // namespace mtk

#endif // MTK_GUI_APPLICATION_HPP

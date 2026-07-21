/**
 * @file Application.cpp
 * @brief Implementation of the AbschiebeRucksack GUI application.
 */
#include "mtk/gui/Application.hpp"
#include "mtk/gui/Theme.hpp"
#include "mtk/core/Platform.hpp"

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

// GL headers differ per platform; GLFW must not pull its own so we control it.
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#if MTK_PLATFORM_MACOS
    #define GL_SILENCE_DEPRECATION
    #include <OpenGL/gl.h>
#elif MTK_PLATFORM_WINDOWS
    #include <windows.h>
    #include <GL/gl.h>
#else
    #include <GL/gl.h>
#endif

#include <algorithm>
#include <cfloat>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <iterator>

namespace mtk {

namespace {
constexpr float kToolbarHeight = 40.0f;
constexpr float kStatusHeight  = 26.0f;

/// @brief Map a log level to a row colour for the log panel.
ImVec4 levelColor(LogLevel l) {
    switch (l) {
        case LogLevel::Debug:   return ImVec4(0.55f, 0.58f, 0.62f, 1.0f);
        case LogLevel::Info:    return ImVec4(0.82f, 0.85f, 0.89f, 1.0f);
        case LogLevel::Warning: return ImVec4(0.95f, 0.77f, 0.28f, 1.0f);
        case LogLevel::Error:   return ImVec4(0.94f, 0.38f, 0.36f, 1.0f);
        default:                return ImVec4(1, 1, 1, 1);
    }
}

/// @brief Colour ramp green->yellow->red for an entropy value in [0,8].
ImU32 entropyColor(double e) {
    const float t = static_cast<float>(std::clamp(e / 8.0, 0.0, 1.0));
    // Interpolate through a teal->amber->red ramp.
    float r, g, b;
    if (t < 0.5f) { const float k = t / 0.5f; r = 0.18f + k * 0.77f; g = 0.74f; b = 0.68f - k * 0.5f; }
    else          { const float k = (t - 0.5f) / 0.5f; r = 0.95f; g = 0.74f - k * 0.36f; b = 0.18f; }
    return ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, 1.0f));
}

/// @brief Human-readable byte count (e.g. "1.50 GiB").
std::string humanSize(std::uint64_t n) {
    const char* units[] = {"B", "KiB", "MiB", "GiB", "TiB"};
    double v = static_cast<double>(n);
    int u = 0;
    while (v >= 1024.0 && u < 4) { v /= 1024.0; ++u; }
    char buf[48];
    std::snprintf(buf, sizeof(buf), u == 0 ? "%.0f %s" : "%.2f %s", v, units[u]);
    return buf;
}
} // namespace

// ==========================================================================
//  Construction / lifecycle
// ==========================================================================
Application::Application()
    : m_logger(std::make_shared<Logger>()),
      m_logSink(std::make_shared<LogBufferSink>()) {
    m_logger->setLevel(LogLevel::Debug);
    m_logger->addSink(m_logSink);
    m_logger->addSink(std::make_shared<ConsoleSink>(true));
    m_logger->info("AbschiebeRucksack started.", "app");
}

Application::~Application() { joinWorker(); }

int Application::run() {
    if (!initWindow()) {
        m_logger->error("Failed to initialise window/GL context.", "gui");
        return 1;
    }
    initImGui();

    while (!glfwWindowShouldClose(m_window)) {
        glfwPollEvents();
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        renderFrame();

        ImGui::Render();
        int w = 0, h = 0;
        glfwGetFramebufferSize(m_window, &w, &h);
        glViewport(0, 0, w, h);
        glClearColor(0.06f, 0.07f, 0.08f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(m_window);
    }

    shutdown();
    return 0;
}

bool Application::initWindow() {
    glfwSetErrorCallback([](int code, const char* desc) {
        std::fprintf(stderr, "[GLFW] error %d: %s\n", code, desc);
    });
    if (!glfwInit()) return false;

    // Request an OpenGL 3.2 Core context (required on macOS for modern GL).
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#if MTK_PLATFORM_MACOS
    glfwWindowHint(GLFW_COCOA_RETINA_FRAMEBUFFER, GLFW_TRUE);
#endif

    m_window = glfwCreateWindow(1400, 880, "AbschiebeRucksack — Memory Forensics Toolkit",
                                nullptr, nullptr);
    if (!m_window) { glfwTerminate(); return false; }
    glfwMakeContextCurrent(m_window);
    glfwSwapInterval(1); // vsync
    return true;
}

void Application::initImGui() {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr; // we manage layout ourselves for a first-run look.

    applyDarkTheme();

    ImGui_ImplGlfw_InitForOpenGL(m_window, true);
    ImGui_ImplOpenGL3_Init("#version 150");
}

void Application::shutdown() {
    joinWorker();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    if (m_window) glfwDestroyWindow(m_window);
    glfwTerminate();
    m_window = nullptr;
}

// ==========================================================================
//  Background loading + scanning
// ==========================================================================
void Application::joinWorker() {
    m_cancel.store(true);
    if (m_worker.joinable()) m_worker.join();
    m_cancel.store(false);
}

void Application::requestOpen(const std::string& path) {
    if (path.empty()) return;
    joinWorker(); // cancel any in-flight scan and wait for it.

    m_loading.store(true);
    m_progress.store(0.0f);
    m_statusText = "Loading " + path + " ...";
    m_logger->info("Opening " + path, "loader");

    StringScanOptions opts;
    opts.minLength = static_cast<std::size_t>(std::max(1, m_minStringLen));
    opts.scanAscii = m_scanAscii;
    opts.scanUtf16 = m_scanUtf16;

    m_worker = std::thread([this, path, opts]() {
        auto opened = MappedFile::open(path);
        if (!opened) {
            m_logger->error("Open failed: " + opened.error().describe(), "loader");
            std::lock_guard<std::mutex> lock(m_dataMutex);
            m_statusText = "Error: " + opened.error().describe();
            m_loading.store(false);
            return;
        }
        MappedFile file = std::move(*opened);
        const auto bytes = file.bytes();
        const std::size_t total = bytes.size();

        // --- Pass 1: entropy profile (0.0 -> 0.4) -------------------------
        constexpr std::size_t kWindow = 4096;
        std::vector<EntropyWindow> entropy;
        entropy.reserve(total / kWindow + 1);
        for (std::size_t off = 0; off < total; off += kWindow) {
            if (m_cancel.load()) return;
            const std::size_t len = std::min(kWindow, total - off);
            entropy.push_back({off, len, shannonEntropy(bytes.subspan(off, len))});
            if ((off & 0xFFFFF) == 0) // update ~every 1 MiB
                m_progress.store(0.4f * static_cast<float>(off) / static_cast<float>(total));
        }

        // --- Pass 2: string scan in chunks (0.4 -> 1.0) -------------------
        StringScanner scanner(opts);
        constexpr std::size_t kChunk = 8u * 1024 * 1024;
        std::vector<FoundString> strings;
        for (std::size_t off = 0; off < total; off += kChunk) {
            if (m_cancel.load()) return;
            const std::size_t len = std::min(kChunk, total - off);
            auto part = scanner.scan(bytes.subspan(off, len), off);
            strings.insert(strings.end(), std::make_move_iterator(part.begin()),
                           std::make_move_iterator(part.end()));
            m_progress.store(0.4f + 0.6f * static_cast<float>(off + len) /
                                    static_cast<float>(total));
        }

        // --- Commit -------------------------------------------------------
        {
            std::lock_guard<std::mutex> lock(m_dataMutex);
            m_file = std::move(file);
            m_entropy = std::move(entropy);
            m_strings = std::move(strings);
            m_statusText = path + "  (" + humanSize(total) + ")";
        }
        m_progress.store(1.0f);
        m_loading.store(false);
        m_logger->info("Scan complete: " + std::to_string(strings.size()) +
                       " strings, " + std::to_string(entropy.size()) + " windows",
                       "loader");
        pushRecent(path);
    });
}

void Application::pushRecent(const std::string& path) {
    // Called from worker thread; guard against the (rare) concurrent read.
    std::lock_guard<std::mutex> lock(m_dataMutex);
    auto it = std::find(m_recentFiles.begin(), m_recentFiles.end(), path);
    if (it != m_recentFiles.end()) m_recentFiles.erase(it);
    m_recentFiles.insert(m_recentFiles.begin(), path);
    if (m_recentFiles.size() > 8) m_recentFiles.resize(8);
}

// ==========================================================================
//  Frame composition — fixed panel layout (no docking branch available)
// ==========================================================================
void Application::renderFrame() {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    drawMenuBar();

    // Toolbar strip directly below the menu bar.
    const float menuH = ImGui::GetFrameHeight();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x, vp->WorkPos.y));
    ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x, kToolbarHeight));
    drawToolbar();

    // Content region between toolbar and status bar.
    const float contentTop = vp->WorkPos.y + kToolbarHeight;
    const float contentH   = vp->WorkSize.y - kToolbarHeight - kStatusHeight;
    const float leftW      = vp->WorkSize.x * 0.34f;

    // Left column: file info (top) + strings (bottom).
    if (m_showFileInfo || m_showStrings) {
        ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x, contentTop), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(leftW, contentH), ImGuiCond_Always);
        ImGui::Begin("##leftcol", nullptr,
                     ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus);
        if (m_showFileInfo) drawFileInfoPanel();
        if (m_showStrings)  drawStringsPanel();
        ImGui::End();
    }

    // Right column: hex (top) + entropy + log (tabbed bottom).
    const float rightX = vp->WorkPos.x + leftW;
    const float rightW = vp->WorkSize.x - leftW;
    ImGui::SetNextWindowPos(ImVec2(rightX, contentTop), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(rightW, contentH), ImGuiCond_Always);
    ImGui::Begin("##rightcol", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                 ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus);
    if (m_showHex) {
        ImGui::BeginChild("hexchild", ImVec2(0, contentH * 0.55f), true);
        drawHexPanel();
        ImGui::EndChild();
    }
    if (ImGui::BeginTabBar("bottomtabs")) {
        if (m_showEntropy && ImGui::BeginTabItem("Entropy")) { drawEntropyPanel(); ImGui::EndTabItem(); }
        if (m_showLog && ImGui::BeginTabItem("Log"))         { drawLogPanel();     ImGui::EndTabItem(); }
        ImGui::EndTabBar();
    }
    ImGui::End();

    drawStatusBar();
    if (m_showAbout) drawAboutPopup();
    m_firstFrame = false;
}

void Application::drawMenuBar() {
    if (!ImGui::BeginMainMenuBar()) return;
    if (ImGui::BeginMenu("File")) {
        if (ImGui::MenuItem("Open dump...")) ImGui::OpenPopup("OpenDumpPopup");
        if (ImGui::BeginMenu("Open Recent", !m_recentFiles.empty())) {
            std::vector<std::string> recent;
            { std::lock_guard<std::mutex> lock(m_dataMutex); recent = m_recentFiles; }
            for (const auto& r : recent)
                if (ImGui::MenuItem(r.c_str())) requestOpen(r);
            ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Export log...")) {
            if (m_logSink->exportTo("abschieberucksack_log.txt"))
                m_logger->info("Log exported to abschieberucksack_log.txt", "app");
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Quit")) glfwSetWindowShouldClose(m_window, GLFW_TRUE);
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("View")) {
        ImGui::MenuItem("File Info", nullptr, &m_showFileInfo);
        ImGui::MenuItem("Strings",   nullptr, &m_showStrings);
        ImGui::MenuItem("Hex Viewer",nullptr, &m_showHex);
        ImGui::MenuItem("Entropy",   nullptr, &m_showEntropy);
        ImGui::MenuItem("Log",       nullptr, &m_showLog);
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Help")) {
        if (ImGui::MenuItem("About")) m_showAbout = true;
        ImGui::EndMenu();
    }
    ImGui::EndMainMenuBar();

    // The "Open dump" popup lives here so the menu item can trigger it.
    if (ImGui::BeginPopup("OpenDumpPopup")) {
        ImGui::TextUnformatted("Path to memory dump:");
        char buf[1024];
        std::snprintf(buf, sizeof(buf), "%s", m_pathInput.c_str());
        if (ImGui::InputText("##path", buf, sizeof(buf),
                             ImGuiInputTextFlags_EnterReturnsTrue)) {
            m_pathInput = buf;
            requestOpen(m_pathInput);
            ImGui::CloseCurrentPopup();
        } else {
            m_pathInput = buf;
        }
        if (ImGui::Button("Open")) { requestOpen(m_pathInput); ImGui::CloseCurrentPopup(); }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

void Application::drawToolbar() {
    ImGui::Begin("##toolbar", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                 ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                 ImGuiWindowFlags_NoBringToFrontOnFocus);
    if (ImGui::Button("Open")) ImGui::OpenPopup("OpenDumpPopup");
    ImGui::SameLine();
    ImGui::BeginDisabled(m_loading.load());
    ImGui::SetNextItemWidth(360);
    char buf[1024];
    std::snprintf(buf, sizeof(buf), "%s", m_pathInput.c_str());
    if (ImGui::InputTextWithHint("##pathbar", "path to .raw / .dmp / .mem ...",
                                 buf, sizeof(buf), ImGuiInputTextFlags_EnterReturnsTrue)) {
        m_pathInput = buf; requestOpen(m_pathInput);
    } else { m_pathInput = buf; }
    ImGui::SameLine();
    if (ImGui::Button("Scan")) requestOpen(m_pathInput);
    ImGui::EndDisabled();

    ImGui::SameLine();
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(90);
    ImGui::InputInt("min len", &m_minStringLen);
    m_minStringLen = std::clamp(m_minStringLen, 1, 256);
    ImGui::SameLine(); ImGui::Checkbox("ASCII", &m_scanAscii);
    ImGui::SameLine(); ImGui::Checkbox("UTF-16", &m_scanUtf16);

    if (m_loading.load()) {
        ImGui::SameLine();
        ImGui::ProgressBar(m_progress.load(), ImVec2(180, 0));
    }
    // Reopen popup here too, so the toolbar button works.
    if (ImGui::BeginPopup("OpenDumpPopup")) {
        ImGui::TextUnformatted("Path to memory dump:");
        char pbuf[1024];
        std::snprintf(pbuf, sizeof(pbuf), "%s", m_pathInput.c_str());
        if (ImGui::InputText("##ppath", pbuf, sizeof(pbuf),
                             ImGuiInputTextFlags_EnterReturnsTrue)) {
            m_pathInput = pbuf; requestOpen(m_pathInput); ImGui::CloseCurrentPopup();
        } else { m_pathInput = pbuf; }
        if (ImGui::Button("Open")) { requestOpen(m_pathInput); ImGui::CloseCurrentPopup(); }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::End();
}

void Application::drawStatusBar() {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x, vp->WorkPos.y + vp->WorkSize.y - kStatusHeight));
    ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x, kStatusHeight));
    ImGui::Begin("##statusbar", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                 ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                 ImGuiWindowFlags_NoBringToFrontOnFocus);
    std::string status;
    { std::lock_guard<std::mutex> lock(m_dataMutex); status = m_statusText; }
    if (m_loading.load()) {
        ImGui::Text("Scanning... %.0f%%", m_progress.load() * 100.0f);
    } else {
        ImGui::TextUnformatted(status.c_str());
    }
    ImGui::End();
}

// ==========================================================================
//  Panels
// ==========================================================================
void Application::drawFileInfoPanel() {
    ImGui::SeparatorText("File Information");
    std::lock_guard<std::mutex> lock(m_dataMutex);
    if (!m_file.isValid()) {
        ImGui::TextDisabled("No dump loaded. Use the toolbar to open one.");
        return;
    }
    ImGui::Text("Path   : %s", m_file.path().c_str());
    ImGui::Text("Size   : %s (%" PRIu64 " bytes)", humanSize(m_file.size()).c_str(),
                static_cast<std::uint64_t>(m_file.size()));
    ImGui::Text("Strings: %zu", m_strings.size());
    ImGui::Text("Windows: %zu", m_entropy.size());
    double avg = 0.0;
    for (const auto& w : m_entropy) avg += w.entropy;
    if (!m_entropy.empty()) avg /= static_cast<double>(m_entropy.size());
    ImGui::Text("Avg entropy: %.3f bits/byte", avg);
    ImGui::Spacing();
}

void Application::drawStringsPanel() {
    ImGui::SeparatorText("Recovered Strings");
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##strfilter", "filter substring...", m_stringFilter,
                             sizeof(m_stringFilter));

    std::vector<const FoundString*> view;
    {
        std::lock_guard<std::mutex> lock(m_dataMutex);
        view.reserve(m_strings.size());
        const std::string filter = m_stringFilter;
        for (const auto& s : m_strings) {
            if (filter.empty() || s.text.find(filter) != std::string::npos)
                view.push_back(&s);
        }
    }

    const ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV |
        ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable | ImGuiTableFlags_Sortable;
    if (ImGui::BeginTable("strings", 3, flags)) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("Offset", ImGuiTableColumnFlags_WidthFixed, 120);
        ImGui::TableSetupColumn("Enc",    ImGuiTableColumnFlags_WidthFixed, 70);
        ImGui::TableSetupColumn("Text",   ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableHeadersRow();

        // Sorting: apply the user's chosen column/direction.
        if (ImGuiTableSortSpecs* sort = ImGui::TableGetSortSpecs()) {
            if (sort->SpecsCount > 0) {
                const auto& s = sort->Specs[0];
                std::sort(view.begin(), view.end(), [&](const FoundString* a, const FoundString* b) {
                    int cmp = 0;
                    switch (s.ColumnIndex) {
                        case 0: cmp = (a->offset < b->offset) ? -1 : (a->offset > b->offset); break;
                        case 1: cmp = static_cast<int>(a->encoding) - static_cast<int>(b->encoding); break;
                        default: cmp = a->text.compare(b->text); break;
                    }
                    return s.SortDirection == ImGuiSortDirection_Ascending ? cmp < 0 : cmp > 0;
                });
            }
        }

        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(view.size()));
        while (clipper.Step()) {
            for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
                const FoundString* s = view[static_cast<std::size_t>(i)];
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                char off[24];
                std::snprintf(off, sizeof(off), "0x%08" PRIX64, s->offset);
                if (ImGui::Selectable(off, false, ImGuiSelectableFlags_SpanAllColumns)) {
                    m_hexGoto = s->offset; m_hexGotoPending = true;
                    m_selectedOffset = s->offset;
                }
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(toString(s->encoding));
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(s->text.c_str());
            }
        }
        ImGui::EndTable();
    }
}

void Application::drawEntropyPanel() {
    std::lock_guard<std::mutex> lock(m_dataMutex);
    if (m_entropy.empty()) { ImGui::TextDisabled("No entropy data."); return; }

    ImGui::TextUnformatted("Entropy heat-strip (green = low, red = high).");
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    const float height = 46.0f;
    const std::size_t n = m_entropy.size();
    const float cellW = width / static_cast<float>(n);

    // Draw one coloured column per window. Hovering shows offset + value.
    for (std::size_t i = 0; i < n; ++i) {
        const float x0 = p0.x + static_cast<float>(i) * cellW;
        dl->AddRectFilled(ImVec2(x0, p0.y), ImVec2(x0 + cellW + 1.0f, p0.y + height),
                          entropyColor(m_entropy[i].entropy));
    }
    ImGui::InvisibleButton("entropystrip", ImVec2(width, height));
    if (ImGui::IsItemHovered()) {
        const float mx = ImGui::GetIO().MousePos.x - p0.x;
        const std::size_t idx = std::min(n - 1,
            static_cast<std::size_t>(mx / cellW));
        const auto& w = m_entropy[idx];
        ImGui::SetTooltip("offset 0x%08" PRIX64 "\nentropy %.3f bits/byte",
                          w.offset, w.entropy);
        if (ImGui::IsItemClicked()) { m_hexGoto = w.offset; m_hexGotoPending = true; }
    }
    ImGui::Spacing();

    // Histogram of the entropy distribution across all windows.
    int buckets[16] = {};
    for (const auto& w : m_entropy)
        buckets[std::min(15, static_cast<int>(w.entropy / 8.0 * 16.0))]++;
    float fb[16];
    for (int i = 0; i < 16; ++i) fb[i] = static_cast<float>(buckets[i]);
    ImGui::PlotHistogram("##enthist", fb, 16, 0, "distribution", 0.0f, FLT_MAX,
                         ImVec2(-1, 90));
}

void Application::drawHexPanel() {
    ImGui::SeparatorText("Hex Viewer");
    // Go-to controls.
    static char gotoBuf[24] = "";
    ImGui::SetNextItemWidth(140);
    if (ImGui::InputTextWithHint("##goto", "hex offset", gotoBuf, sizeof(gotoBuf),
                                 ImGuiInputTextFlags_EnterReturnsTrue |
                                 ImGuiInputTextFlags_CharsHexadecimal)) {
        m_hexGoto = std::strtoull(gotoBuf, nullptr, 16);
        m_hexGotoPending = true;
        m_selectedOffset = m_hexGoto;
    }
    ImGui::SameLine();
    if (ImGui::Button("Go")) {
        m_hexGoto = std::strtoull(gotoBuf, nullptr, 16);
        m_hexGotoPending = true; m_selectedOffset = m_hexGoto;
    }

    std::lock_guard<std::mutex> lock(m_dataMutex);
    if (!m_file.isValid()) { ImGui::TextDisabled("No dump loaded."); return; }

    const auto bytes = m_file.bytes();
    constexpr int kCols = 16;
    const int rows = static_cast<int>((bytes.size() + kCols - 1) / kCols);

    ImGui::BeginChild("hexscroll", ImVec2(0, 0), false, ImGuiWindowFlags_HorizontalScrollbar);
    // Monospace-ish alignment relies on the default font's fixed digit width.
    ImGuiListClipper clipper;
    clipper.Begin(rows, ImGui::GetTextLineHeightWithSpacing());

    // Honour a pending "go to offset" by scrolling to its row.
    if (m_hexGotoPending) {
        const int targetRow = static_cast<int>(m_hexGoto / kCols);
        ImGui::SetScrollY(static_cast<float>(targetRow) *
                          ImGui::GetTextLineHeightWithSpacing());
        m_hexGotoPending = false;
    }

    while (clipper.Step()) {
        for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
            const std::size_t base = static_cast<std::size_t>(row) * kCols;
            std::string line;
            char tmp[16];
            std::snprintf(tmp, sizeof(tmp), "%08zX  ", base);
            line = tmp;
            std::string ascii;
            for (int col = 0; col < kCols; ++col) {
                const std::size_t idx = base + static_cast<std::size_t>(col);
                if (idx < bytes.size()) {
                    std::snprintf(tmp, sizeof(tmp), "%02X ", bytes[idx]);
                    line += tmp;
                    const std::uint8_t ch = bytes[idx];
                    ascii += (ch >= 0x20 && ch <= 0x7E) ? static_cast<char>(ch) : '.';
                } else {
                    line += "   ";
                    ascii += ' ';
                }
                if (col == 7) line += ' ';
            }
            line += " |" + ascii + "|";

            // Highlight the row containing the selected offset.
            const bool sel = m_selectedOffset >= base &&
                             m_selectedOffset < base + kCols;
            if (sel) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.18f, 0.74f, 0.68f, 1.0f));
            ImGui::TextUnformatted(line.c_str());
            if (sel) ImGui::PopStyleColor();
        }
    }
    ImGui::EndChild();
}

void Application::drawLogPanel() {
    if (ImGui::Button("Clear")) m_logSink->clear();
    ImGui::SameLine();
    if (ImGui::Button("Export")) {
        if (m_logSink->exportTo("abschieberucksack_log.txt"))
            m_logger->info("Log exported.", "app");
    }
    ImGui::Separator();
    ImGui::BeginChild("logscroll", ImVec2(0, 0), false);
    for (const auto& line : m_logSink->snapshot()) {
        ImGui::PushStyleColor(ImGuiCol_Text, levelColor(line.level));
        ImGui::Text("%s [%.*s] %s", line.time.c_str(),
                    static_cast<int>(toString(line.level).size()),
                    toString(line.level).data(), line.text.c_str());
        ImGui::PopStyleColor();
    }
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 4.0f)
        ImGui::SetScrollHereY(1.0f); // auto-scroll when pinned to bottom.
    ImGui::EndChild();
}

void Application::drawAboutPopup() {
    ImGui::OpenPopup("About AbschiebeRucksack");
    if (ImGui::BeginPopupModal("About AbschiebeRucksack", &m_showAbout,
                               ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("AbschiebeRucksack");
        ImGui::TextDisabled("Cross-platform Memory Forensics Toolkit");
        ImGui::Separator();
        ImGui::TextUnformatted("Windows / Linux / macOS");
        ImGui::TextUnformatted("C17 + C++20 · Dear ImGui · GLFW · OpenGL");
        ImGui::Spacing();
        if (ImGui::Button("Close")) { m_showAbout = false; ImGui::CloseCurrentPopup(); }
        ImGui::EndPopup();
    }
}

} // namespace mtk

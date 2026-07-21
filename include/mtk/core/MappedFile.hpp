/**
 * @file MappedFile.hpp
 * @brief RAII wrapper around a read-only memory-mapped file.
 *
 * Memory dumps are frequently multi-gigabyte. Rather than reading them into a
 * heap buffer, the toolkit maps them into the address space so the OS pages in
 * data on demand. This class abstracts the platform differences:
 *   - Windows : CreateFileMapping / MapViewOfFile
 *   - POSIX   : open / mmap (Linux and macOS share this path)
 *
 * The object is move-only and unmaps automatically on destruction (RAII). All
 * access is bounds-checked through span-returning helpers, satisfying the
 * "safe boundary checking" and "never crash" requirements.
 *
 * @copyright MIT
 */
#ifndef MTK_CORE_MAPPEDFILE_HPP
#define MTK_CORE_MAPPEDFILE_HPP

#include "mtk/core/Error.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace mtk {

/**
 * @brief Read-only view of a file backed by an OS memory mapping.
 */
class MappedFile {
public:
    /// @brief Construct an empty (unmapped) instance.
    MappedFile() = default;

    /// @brief Unmaps the file if mapped.
    ~MappedFile();

    // Move-only: a mapping is a unique OS resource.
    MappedFile(MappedFile&& other) noexcept;
    MappedFile& operator=(MappedFile&& other) noexcept;
    MappedFile(const MappedFile&) = delete;
    MappedFile& operator=(const MappedFile&) = delete;

    /**
     * @brief Map a file read-only into memory.
     * @param path Filesystem path to the dump.
     * @return A ready MappedFile on success, or an Error describing why the
     *         open/map failed (missing file, permissions, empty file, ...).
     */
    [[nodiscard]] static Result<MappedFile> open(const std::string& path);

    /// @return true if a file is currently mapped.
    [[nodiscard]] bool isValid() const noexcept { return m_data != nullptr; }

    /// @return Total size of the mapped file in bytes.
    [[nodiscard]] std::size_t size() const noexcept { return m_size; }

    /// @return Read-only pointer to the first mapped byte (nullptr if invalid).
    [[nodiscard]] const std::uint8_t* data() const noexcept { return m_data; }

    /// @return The entire file as a bounds-carrying span.
    [[nodiscard]] std::span<const std::uint8_t> bytes() const noexcept {
        return {m_data, m_size};
    }

    /**
     * @brief Obtain a bounds-checked sub-view of the mapping.
     * @param offset Byte offset from the start of the file.
     * @param length Number of bytes requested.
     * @return A span on success; OutOfRange error if the window escapes the file.
     */
    [[nodiscard]] Result<std::span<const std::uint8_t>>
    view(std::size_t offset, std::size_t length) const;

    /// @return The path this mapping was opened from.
    [[nodiscard]] const std::string& path() const noexcept { return m_path; }

private:
    void reset() noexcept; ///< Release the mapping and zero all members.

    const std::uint8_t* m_data{nullptr}; ///< Base of the mapped region.
    std::size_t         m_size{0};       ///< Length of the mapping.
    std::string         m_path;          ///< Source path (for diagnostics).

    // Opaque OS handles kept as void*/int so this header pulls in no platform
    // headers. Interpreted in MappedFile.cpp per platform.
    void* m_osMapping{nullptr}; ///< Windows: file-mapping HANDLE; POSIX: unused.
    void* m_osFile{nullptr};    ///< Windows: file HANDLE; POSIX: fd stored as intptr.
};

} // namespace mtk

#endif // MTK_CORE_MAPPEDFILE_HPP

/**
 * @file MappedFile.cpp
 * @brief Platform implementations of the read-only memory-mapped file.
 */
#include "mtk/core/MappedFile.hpp"
#include "mtk/core/Platform.hpp"

#include <utility>

#if MTK_PLATFORM_WINDOWS
    #include <windows.h>
#else
    #include <cerrno>
    #include <cstring>
    #include <fcntl.h>
    #include <sys/mman.h>
    #include <sys/stat.h>
    #include <unistd.h>
#endif

namespace mtk {

MappedFile::~MappedFile() { reset(); }

MappedFile::MappedFile(MappedFile&& other) noexcept
    : m_data(other.m_data), m_size(other.m_size), m_path(std::move(other.m_path)),
      m_osMapping(other.m_osMapping), m_osFile(other.m_osFile) {
    other.m_data = nullptr;
    other.m_size = 0;
    other.m_osMapping = nullptr;
    other.m_osFile = nullptr;
}

MappedFile& MappedFile::operator=(MappedFile&& other) noexcept {
    if (this != &other) {
        reset();
        m_data = other.m_data;
        m_size = other.m_size;
        m_path = std::move(other.m_path);
        m_osMapping = other.m_osMapping;
        m_osFile = other.m_osFile;
        other.m_data = nullptr;
        other.m_size = 0;
        other.m_osMapping = nullptr;
        other.m_osFile = nullptr;
    }
    return *this;
}

Result<std::span<const std::uint8_t>>
MappedFile::view(std::size_t offset, std::size_t length) const {
    if (!isValid()) {
        return makeError<std::span<const std::uint8_t>>(
            ErrorCode::InvalidArgument, "view() on an unmapped file");
    }
    // Overflow-safe bounds check: offset + length must not wrap or exceed size.
    if (offset > m_size || length > m_size - offset) {
        return makeError<std::span<const std::uint8_t>>(
            ErrorCode::OutOfRange, "requested window exceeds file size");
    }
    return std::span<const std::uint8_t>{m_data + offset, length};
}

// ---------------------------------------------------------------------------
// Windows implementation
// ---------------------------------------------------------------------------
#if MTK_PLATFORM_WINDOWS

Result<MappedFile> MappedFile::open(const std::string& path) {
    MappedFile mf;
    mf.m_path = path;

    HANDLE file = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return makeError<MappedFile>(ErrorCode::IoError,
                                     "CreateFile failed for " + path);
    }

    LARGE_INTEGER sz;
    if (!GetFileSizeEx(file, &sz)) {
        CloseHandle(file);
        return makeError<MappedFile>(ErrorCode::IoError, "GetFileSizeEx failed");
    }
    if (sz.QuadPart == 0) {
        CloseHandle(file);
        return makeError<MappedFile>(ErrorCode::InvalidArgument, "file is empty");
    }

    HANDLE mapping = CreateFileMappingA(file, nullptr, PAGE_READONLY, 0, 0, nullptr);
    if (!mapping) {
        CloseHandle(file);
        return makeError<MappedFile>(ErrorCode::OutOfMemory, "CreateFileMapping failed");
    }

    void* base = MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0);
    if (!base) {
        CloseHandle(mapping);
        CloseHandle(file);
        return makeError<MappedFile>(ErrorCode::OutOfMemory, "MapViewOfFile failed");
    }

    mf.m_data = static_cast<const std::uint8_t*>(base);
    mf.m_size = static_cast<std::size_t>(sz.QuadPart);
    mf.m_osMapping = mapping;
    mf.m_osFile = file;
    return Result<MappedFile>(std::move(mf));
}

void MappedFile::reset() noexcept {
    if (m_data) UnmapViewOfFile(const_cast<std::uint8_t*>(m_data));
    if (m_osMapping) CloseHandle(static_cast<HANDLE>(m_osMapping));
    if (m_osFile) CloseHandle(static_cast<HANDLE>(m_osFile));
    m_data = nullptr;
    m_size = 0;
    m_osMapping = nullptr;
    m_osFile = nullptr;
}

// ---------------------------------------------------------------------------
// POSIX implementation (Linux + macOS)
// ---------------------------------------------------------------------------
#else

Result<MappedFile> MappedFile::open(const std::string& path) {
    MappedFile mf;
    mf.m_path = path;

    const int fd = ::open(path.c_str(), O_RDONLY);
    if (fd < 0) {
        const int e = errno;
        const auto code = (e == EACCES) ? ErrorCode::PermissionDenied
                                        : ErrorCode::IoError;
        return makeError<MappedFile>(code,
            "open(" + path + ") failed: " + std::strerror(e));
    }

    struct stat st{};
    if (::fstat(fd, &st) != 0) {
        ::close(fd);
        return makeError<MappedFile>(ErrorCode::IoError, "fstat failed");
    }
    if (st.st_size == 0) {
        ::close(fd);
        return makeError<MappedFile>(ErrorCode::InvalidArgument, "file is empty");
    }

    // MAP_PRIVATE read-only mapping. Note: MAP_POPULATE (pre-fault) exists on
    // Linux but not macOS, so we deliberately omit it for portability and rely
    // on demand paging — which is the desired behaviour for huge dumps anyway.
    void* base = ::mmap(nullptr, static_cast<std::size_t>(st.st_size),
                        PROT_READ, MAP_PRIVATE, fd, 0);
    if (base == MAP_FAILED) {
        ::close(fd);
        return makeError<MappedFile>(ErrorCode::OutOfMemory,
            std::string("mmap failed: ") + std::strerror(errno));
    }

    mf.m_data = static_cast<const std::uint8_t*>(base);
    mf.m_size = static_cast<std::size_t>(st.st_size);
    // Store the fd inside the void* slot; the mapping stays valid after close()
    // on POSIX, but we keep the fd so behaviour is symmetric and explicit.
    mf.m_osFile = reinterpret_cast<void*>(static_cast<std::intptr_t>(fd));
    return Result<MappedFile>(std::move(mf));
}

void MappedFile::reset() noexcept {
    if (m_data) {
        ::munmap(const_cast<std::uint8_t*>(m_data), m_size);
    }
    if (m_osFile) {
        ::close(static_cast<int>(reinterpret_cast<std::intptr_t>(m_osFile)));
    }
    m_data = nullptr;
    m_size = 0;
    m_osFile = nullptr;
}

#endif

} // namespace mtk

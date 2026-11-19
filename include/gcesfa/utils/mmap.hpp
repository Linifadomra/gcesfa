#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <stdexcept>
#include <system_error>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__SWITCH__)
#include <cstdio>
#include <cstdlib>
#else
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace gcesfa::utils {

/**
 * @brief Lightweight cross-platform RAII memory-mapped file reader.
 *
 * Provides a read-only std::span<const uint8_t> view over a file or subregion
 * on disk without copying file contents into RAM.
 */
class MemoryMapping {
public:
    MemoryMapping() = default;

    MemoryMapping(const std::filesystem::path& path, uint64_t offset = 0, uint64_t length = 0) {
        Open(path, offset, length);
    }

    ~MemoryMapping() {
        Close();
    }

    MemoryMapping(const MemoryMapping&) = delete;
    MemoryMapping& operator=(const MemoryMapping&) = delete;

    MemoryMapping(MemoryMapping&& other) noexcept
        : mAddr(other.mAddr)
        , mLength(other.mLength)
        , mAlignedAddr(other.mAlignedAddr)
        , mAlignedLength(other.mAlignedLength)
#if defined(_WIN32)
        , mFileHandle(other.mFileHandle)
        , mMapHandle(other.mMapHandle)
#endif
    {
        other.mAddr = nullptr;
        other.mLength = 0;
        other.mAlignedAddr = nullptr;
        other.mAlignedLength = 0;
#if defined(_WIN32)
        other.mFileHandle = INVALID_HANDLE_VALUE;
        other.mMapHandle = NULL;
#endif
    }

    MemoryMapping& operator=(MemoryMapping&& other) noexcept {
        if (this != &other) {
            Close();
            mAddr = other.mAddr;
            mLength = other.mLength;
            mAlignedAddr = other.mAlignedAddr;
            mAlignedLength = other.mAlignedLength;
#if defined(_WIN32)
            mFileHandle = other.mFileHandle;
            mMapHandle = other.mMapHandle;
            other.mFileHandle = INVALID_HANDLE_VALUE;
            other.mMapHandle = NULL;
#endif
            other.mAddr = nullptr;
            other.mLength = 0;
            other.mAlignedAddr = nullptr;
            other.mAlignedLength = 0;
        }
        return *this;
    }

    void Open(const std::filesystem::path& path, uint64_t offset = 0, uint64_t length = 0) {
        Close();

        std::error_code ec;
        uint64_t fileSize = std::filesystem::file_size(path, ec);
        if (ec) {
            throw std::runtime_error("MemoryMapping: failed to get file size for " + path.string() + ": " + ec.message());
        }

        if (offset >= fileSize) {
            throw std::out_of_range("MemoryMapping: offset exceeds file size for " + path.string());
        }

        if (length == 0 || offset + length > fileSize) {
            length = fileSize - offset;
        }

        if (length == 0) {
            return;
        }

#if defined(_WIN32)
        mFileHandle = CreateFileW(
            path.c_str(),
            GENERIC_READ,
            FILE_SHARE_READ,
            NULL,
            OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL,
            NULL);

        if (mFileHandle == INVALID_HANDLE_VALUE) {
            throw std::runtime_error("MemoryMapping: failed to open file " + path.string());
        }

        mMapHandle = CreateFileMappingW(
            mFileHandle,
            NULL,
            PAGE_READONLY,
            0,
            0,
            NULL);

        if (mMapHandle == NULL) {
            CloseHandle(mFileHandle);
            mFileHandle = INVALID_HANDLE_VALUE;
            throw std::runtime_error("MemoryMapping: failed to create file mapping for " + path.string());
        }

        SYSTEM_INFO sysInfo;
        GetSystemInfo(&sysInfo);
        DWORD gran = sysInfo.dwAllocationGranularity;
        uint64_t alignedOffset = (offset / gran) * gran;
        uint64_t delta = offset - alignedOffset;
        uint64_t mapLength = length + delta;

        ULARGE_INTEGER offsetLarge;
        offsetLarge.QuadPart = alignedOffset;

        void* mapped = MapViewOfFile(
            mMapHandle,
            FILE_MAP_READ,
            offsetLarge.HighPart,
            offsetLarge.LowPart,
            static_cast<SIZE_T>(mapLength));

        if (!mapped) {
            Close();
            throw std::runtime_error("MemoryMapping: MapViewOfFile failed for " + path.string());
        }

        mAlignedAddr = mapped;
        mAlignedLength = static_cast<size_t>(mapLength);
        mAddr = static_cast<const uint8_t*>(mapped) + delta;
        mLength = static_cast<size_t>(length);
#elif defined(__SWITCH__)
        FILE* file = std::fopen(path.c_str(), "rb");
        if (!file) {
            throw std::runtime_error("MemoryMapping: failed to open file " + path.string());
        }

        void* buffer = std::malloc(static_cast<size_t>(length));
        const bool loaded = buffer &&
            std::fseek(file, static_cast<long>(offset), SEEK_SET) == 0 &&
            std::fread(buffer, 1, static_cast<size_t>(length), file) == static_cast<size_t>(length);
        std::fclose(file);

        if (!loaded) {
            std::free(buffer);
            throw std::runtime_error("MemoryMapping: failed to read file " + path.string());
        }

        mAlignedAddr = buffer;
        mAlignedLength = static_cast<size_t>(length);
        mAddr = static_cast<const uint8_t*>(buffer);
        mLength = static_cast<size_t>(length);
#else
        int fd = ::open(path.c_str(), O_RDONLY);
        if (fd < 0) {
            throw std::runtime_error("MemoryMapping: failed to open file " + path.string());
        }

        long pageSize = ::sysconf(_SC_PAGE_SIZE);
        if (pageSize <= 0) pageSize = 4096;

        uint64_t alignedOffset = (offset / static_cast<uint64_t>(pageSize)) * static_cast<uint64_t>(pageSize);
        uint64_t delta = offset - alignedOffset;
        uint64_t mapLength = length + delta;

        void* mapped = ::mmap(nullptr, static_cast<size_t>(mapLength), PROT_READ, MAP_PRIVATE | MAP_FILE, fd, static_cast<off_t>(alignedOffset));
        ::close(fd);

        if (mapped == MAP_FAILED) {
            throw std::runtime_error("MemoryMapping: mmap failed for " + path.string());
        }

        mAlignedAddr = mapped;
        mAlignedLength = static_cast<size_t>(mapLength);
        mAddr = static_cast<const uint8_t*>(mapped) + delta;
        mLength = static_cast<size_t>(length);
#endif
    }

    void Close() {
#if defined(_WIN32)
        if (mAlignedAddr) {
            UnmapViewOfFile(mAlignedAddr);
            mAlignedAddr = nullptr;
        }
        if (mMapHandle) {
            CloseHandle(mMapHandle);
            mMapHandle = NULL;
        }
        if (mFileHandle != INVALID_HANDLE_VALUE) {
            CloseHandle(mFileHandle);
            mFileHandle = INVALID_HANDLE_VALUE;
        }
#elif defined(__SWITCH__)
        std::free(mAlignedAddr);
        mAlignedAddr = nullptr;
        mAlignedLength = 0;
#else
        if (mAlignedAddr && mAlignedLength > 0) {
            ::munmap(mAlignedAddr, mAlignedLength);
            mAlignedAddr = nullptr;
            mAlignedLength = 0;
        }
#endif
        mAddr = nullptr;
        mLength = 0;
    }

    bool IsValid() const { return mAddr != nullptr && mLength > 0; }
    const uint8_t* Data() const { return mAddr; }
    size_t Size() const { return mLength; }
    std::span<const uint8_t> GetSpan() const { return { mAddr, mLength }; }

private:
    const uint8_t* mAddr = nullptr;
    size_t mLength = 0;
    void* mAlignedAddr = nullptr;
    size_t mAlignedLength = 0;
#if defined(_WIN32)
    HANDLE mFileHandle = INVALID_HANDLE_VALUE;
    HANDLE mMapHandle = NULL;
#endif
};

} // namespace gcesfa::utils

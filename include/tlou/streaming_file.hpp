#pragma once

#include <cstddef>
#include <cstdint>
#include <list>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace tlou {

class StreamingFile final {
public:
    struct CacheStats {
        std::uint64_t block_loads = 0;
        std::uint64_t cache_hits = 0;
        std::uint64_t evictions = 0;
        std::uint64_t bytes_from_disk = 0;
        std::size_t cache_bytes = 0;
        std::size_t cache_blocks = 0;
    };

    explicit StreamingFile(const std::string& path,
                           std::size_t block_size = 256 * 1024,
                           std::size_t max_cache_bytes = 8 * 1024 * 1024);
    ~StreamingFile();

    StreamingFile(const StreamingFile&) = delete;
    StreamingFile& operator=(const StreamingFile&) = delete;
    StreamingFile(StreamingFile&&) = delete;
    StreamingFile& operator=(StreamingFile&&) = delete;

    std::size_t read_at(std::uint64_t offset, void* destination, std::size_t size);

    std::uint64_t file_size() const noexcept { return file_size_; }
    std::size_t block_size() const noexcept { return block_size_; }
    std::size_t cache_limit_bytes() const noexcept { return cache_limit_bytes_; }

    CacheStats stats() const;
    void clear_cache();

private:
    struct Block {
        std::vector<std::uint8_t> bytes;
        std::list<std::uint64_t>::iterator lru_position;
    };

    const Block& get_block_locked(std::uint64_t block_index);
    void load_block_locked(std::uint64_t block_index);

    int fd_ = -1;
    std::uint64_t file_size_ = 0;
    std::size_t block_size_ = 0;
    std::size_t cache_limit_bytes_ = 0;
    std::size_t capacity_blocks_ = 0;

    mutable std::mutex mutex_;
    std::list<std::uint64_t> lru_;
    std::unordered_map<std::uint64_t, Block> blocks_;
    CacheStats stats_;
};

} // namespace tlou

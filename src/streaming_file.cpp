#include "tlou/streaming_file.hpp"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <system_error>

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

namespace tlou {
namespace {

[[noreturn]] void throw_errno(const char* operation, const std::string& path) {
    throw std::system_error(errno, std::generic_category(), std::string(operation) + ": " + path);
}

} // namespace

StreamingFile::StreamingFile(const std::string& path,
                             std::size_t block_size,
                             std::size_t max_cache_bytes)
    : block_size_(block_size), cache_limit_bytes_(max_cache_bytes) {
    if (block_size_ == 0) {
        throw std::invalid_argument("block_size must be greater than zero");
    }
    if (max_cache_bytes < block_size_) {
        throw std::invalid_argument("max_cache_bytes must hold at least one full block");
    }

    fd_ = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd_ < 0) {
        throw_errno("open", path);
    }

    struct stat st {};
    if (::fstat(fd_, &st) != 0) {
        const int saved_errno = errno;
        ::close(fd_);
        fd_ = -1;
        errno = saved_errno;
        throw_errno("fstat", path);
    }
    if (st.st_size < 0) {
        ::close(fd_);
        fd_ = -1;
        throw std::runtime_error("file has a negative size: " + path);
    }
    file_size_ = static_cast<std::uint64_t>(st.st_size);
    capacity_blocks_ = max_cache_bytes / block_size_;
    if (capacity_blocks_ == 0) {
        capacity_blocks_ = 1;
    }
}

StreamingFile::~StreamingFile() {
    if (fd_ >= 0) {
        ::close(fd_);
    }
}

std::size_t StreamingFile::read_at(std::uint64_t offset, void* destination, std::size_t size) {
    if (size == 0 || offset >= file_size_) {
        return 0;
    }
    if (destination == nullptr) {
        throw std::invalid_argument("destination must not be null for a non-empty read");
    }

    const std::uint64_t available = file_size_ - offset;
    const std::size_t wanted = static_cast<std::size_t>(
        std::min<std::uint64_t>(available, static_cast<std::uint64_t>(size)));

    auto* output = static_cast<std::uint8_t*>(destination);
    std::size_t copied = 0;
    std::lock_guard<std::mutex> lock(mutex_);

    while (copied < wanted) {
        const std::uint64_t position = offset + static_cast<std::uint64_t>(copied);
        const std::uint64_t block_index = position / static_cast<std::uint64_t>(block_size_);
        const std::size_t within_block = static_cast<std::size_t>(position % block_size_);
        const Block& block = get_block_locked(block_index);
        if (within_block >= block.bytes.size()) {
            break;
        }

        const std::size_t available_in_block = block.bytes.size() - within_block;
        const std::size_t amount = std::min(available_in_block, wanted - copied);
        std::memcpy(output + copied, block.bytes.data() + within_block, amount);
        copied += amount;
    }
    return copied;
}

const StreamingFile::Block& StreamingFile::get_block_locked(std::uint64_t block_index) {
    auto found = blocks_.find(block_index);
    if (found != blocks_.end()) {
        ++stats_.cache_hits;
        lru_.splice(lru_.begin(), lru_, found->second.lru_position);
        found->second.lru_position = lru_.begin();
        return found->second;
    }

    load_block_locked(block_index);
    return blocks_.at(block_index);
}

void StreamingFile::load_block_locked(std::uint64_t block_index) {
    const std::uint64_t block_start = block_index * static_cast<std::uint64_t>(block_size_);
    if (block_start >= file_size_) {
        throw std::out_of_range("requested block begins beyond EOF");
    }

    const std::uint64_t remaining = file_size_ - block_start;
    const std::size_t target_size = static_cast<std::size_t>(
        std::min<std::uint64_t>(remaining, static_cast<std::uint64_t>(block_size_)));
    std::vector<std::uint8_t> data(target_size);
    std::size_t total = 0;

    while (total < target_size) {
        const std::uint64_t absolute = block_start + static_cast<std::uint64_t>(total);
        if (absolute > static_cast<std::uint64_t>(std::numeric_limits<off_t>::max())) {
            throw std::overflow_error("file offset does not fit off_t");
        }
        const ssize_t result = ::pread(fd_, data.data() + total, target_size - total,
                                       static_cast<off_t>(absolute));
        if (result < 0) {
            if (errno == EINTR) {
                continue;
            }
            throw_errno("pread", "open file descriptor");
        }
        if (result == 0) {
            break;
        }
        total += static_cast<std::size_t>(result);
    }
    data.resize(total);
    if (data.empty()) {
        throw std::runtime_error("unexpected EOF while loading a cache block");
    }

    while (blocks_.size() >= capacity_blocks_) {
        const std::uint64_t victim = lru_.back();
        auto it = blocks_.find(victim);
        if (it != blocks_.end()) {
            stats_.cache_bytes -= it->second.bytes.size();
            blocks_.erase(it);
        }
        lru_.pop_back();
        ++stats_.evictions;
    }

    lru_.push_front(block_index);
    Block block;
    block.bytes = std::move(data);
    block.lru_position = lru_.begin();
    stats_.cache_bytes += block.bytes.size();
    stats_.bytes_from_disk += block.bytes.size();
    ++stats_.block_loads;
    blocks_.emplace(block_index, std::move(block));
    stats_.cache_blocks = blocks_.size();
}

StreamingFile::CacheStats StreamingFile::stats() const {
    std::lock_guard<std::mutex> lock(mutex_);
    CacheStats result = stats_;
    result.cache_blocks = blocks_.size();
    return result;
}

void StreamingFile::clear_cache() {
    std::lock_guard<std::mutex> lock(mutex_);
    blocks_.clear();
    lru_.clear();
    stats_.cache_bytes = 0;
    stats_.cache_blocks = 0;
}

} // namespace tlou

#include "tlou/streaming_file.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include <unistd.h>

static void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

int main() {
    std::string path;
    try {
        std::vector<std::uint8_t> expected(700123);
        for (std::size_t i = 0; i < expected.size(); ++i)
            expected[i] = static_cast<std::uint8_t>((i * 31U + 7U) & 0xffU);

        std::string temp = "/tmp/tlou-streaming-test-XXXXXX";
        std::vector<char> name(temp.begin(), temp.end());
        name.push_back('\0');
        int fd = ::mkstemp(name.data());
        if (fd < 0) throw std::runtime_error("mkstemp failed");
        path = name.data();

        std::size_t written = 0;
        while (written < expected.size()) {
            ssize_t n = ::write(fd, expected.data() + written, expected.size() - written);
            if (n <= 0) {
                ::close(fd);
                throw std::runtime_error("temporary file write failed");
            }
            written += static_cast<std::size_t>(n);
        }
        ::close(fd);

        constexpr std::size_t block = 64 * 1024;
        constexpr std::size_t limit = 2 * block;
        tlou::StreamingFile file(path, block, limit);
        require(file.file_size() == expected.size(), "file size mismatch");

        std::vector<std::uint8_t> actual(600000);
        auto count = file.read_at(65520, actual.data(), actual.size());
        require(count == actual.size(), "cross-block read length mismatch");
        require(std::equal(actual.begin(), actual.end(), expected.begin() + 65520),
                "cross-block read content mismatch");

        std::uint8_t small[32]{};
        const std::uint64_t offset = 9 * block + 17;
        require(file.read_at(offset, small, sizeof(small)) == sizeof(small), "read failed");
        require(file.read_at(offset, small, sizeof(small)) == sizeof(small), "cached read failed");
        require(std::equal(std::begin(small), std::end(small),
                           expected.begin() + static_cast<std::ptrdiff_t>(offset)),
                "cached content mismatch");

        std::uint8_t tail[20]{};
        require(file.read_at(expected.size() - 10, tail, sizeof(tail)) == 10, "EOF length mismatch");
        require(file.read_at(expected.size(), tail, sizeof(tail)) == 0, "read at EOF should be zero");

        const auto stats = file.stats();
        require(stats.cache_hits > 0, "expected cache hit");
        require(stats.evictions > 0, "expected LRU eviction");
        require(stats.cache_bytes <= limit, "cache memory limit exceeded");
        require(stats.cache_blocks <= limit / block, "cache block limit exceeded");

        file.clear_cache();
        require(file.stats().cache_bytes == 0, "cache clear failed");
        ::unlink(path.c_str());
        std::cout << "PASS: streaming reads, EOF, cache hits, LRU eviction, and memory cap\n";
        std::cout << "blocks_loaded=" << stats.block_loads
                  << " hits=" << stats.cache_hits
                  << " evictions=" << stats.evictions
                  << " disk_bytes=" << stats.bytes_from_disk
                  << " peak_cache_bytes=" << stats.cache_bytes << '\n';
        return 0;
    } catch (const std::exception& e) {
        if (!path.empty()) ::unlink(path.c_str());
        std::cerr << "FAIL: " << e.what() << '\n';
        return 1;
    }
}

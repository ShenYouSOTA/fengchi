#pragma once

#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <tuple>
#include <unistd.h>
#include <utility>

namespace fengchi {
namespace testing {

/**
 * RAII temporary file.
 *
 * Creates a unique path under the system temporary directory. The file is
 * deleted when the object goes out of scope, even if the test fails or throws.
 */
class TempFile {
  public:
    TempFile() : TempFile("fengchi_test") {}

    explicit TempFile(std::string_view prefix) {
        namespace fs   = std::filesystem;
        const auto tmp = fs::temp_directory_path();
        path_          = (tmp / (std::string{prefix} + "_XXXXXX")).string();

        int fd = mkstemp(path_.data());
        if (fd < 0) {
            throw std::runtime_error("TempFile: failed to create temporary file");
        }
        ::close(fd);
    }

    TempFile(const TempFile&)            = delete;
    TempFile& operator=(const TempFile&) = delete;

    TempFile(TempFile&& other) noexcept : path_(std::exchange(other.path_, "")) {}
    TempFile& operator=(TempFile&& other) noexcept {
        if (this != &other) {
            remove_if_exists();
            path_ = std::exchange(other.path_, "");
        }
        return *this;
    }

    ~TempFile() { remove_if_exists(); }

    [[nodiscard]] const std::string& path() const noexcept { return path_; }

  private:
    void remove_if_exists() {
        if (!path_.empty()) {
            std::ignore = std::filesystem::remove(path_);
            path_.clear();
        }
    }

    std::string path_;
};

} // namespace testing
} // namespace fengchi

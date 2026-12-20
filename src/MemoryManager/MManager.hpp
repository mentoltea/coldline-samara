#pragma once

#include <cstddef>

class MManager final {
public:
    MManager() = delete;

    template <typename T>
    static T* allocate(std::size_t sizeBytes = sizeof(T)) {
        return static_cast<T*>(allocateBytes(sizeBytes));
    }

    static void free(void* pointer) noexcept;

    template <typename T>
    static void destroy(T* pointer) {
        pointer->~T();
        free(pointer);
    }

    static void reservePages(std::size_t count);
    static void printPageInfo();
    static void releasePages() noexcept;

private:
    static void* allocateBytes(std::size_t sizeBytes);
};

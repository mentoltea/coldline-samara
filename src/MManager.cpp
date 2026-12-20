#include "MManager.hpp"
#include "memmanager.h"

void* MManager::allocateBytes(std::size_t sizeBytes) {
    return memloc(sizeBytes);
}

void MManager::free(void* pointer) noexcept {
    memfree(pointer);
}

void MManager::reservePages(std::size_t count) {
    prealloc(count * PAGE_SIZE);
}

void MManager::printPageInfo() {
    page_info(0);
}

void MManager::releasePages() noexcept {
    destroy_pages();
}

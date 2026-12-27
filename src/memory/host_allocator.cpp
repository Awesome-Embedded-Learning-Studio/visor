#include <aex/hosts/host_bindings.hpp>
#include <aex/memory/layout.hpp>
#include <new>

namespace aex::host {

void* Allocate(memory::Layout layout) noexcept {
    if (layout.size == 0 || !layout.is_valid()) {
        return nullptr;
    }
    if (layout.alignment > __STDCPP_DEFAULT_NEW_ALIGNMENT__) {
        return ::operator new(layout.size, std::align_val_t{layout.alignment}, std::nothrow);
    }
    return ::operator new(layout.size, std::nothrow);
}

void Deallocate(void* ptr, memory::Layout layout) noexcept {
    if (ptr == nullptr) {
        return;
    }
    if (layout.alignment > __STDCPP_DEFAULT_NEW_ALIGNMENT__) {
        ::operator delete(ptr, std::align_val_t{layout.alignment});
    } else {
        ::operator delete(ptr);
    }
}

} // namespace aex::host

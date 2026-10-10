#include "AllocationCounter.h"

#include <algorithm>
#include <cstdlib>
#include <new>

#if defined(_WIN32)
#include <malloc.h>
#endif

#if defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer) || __has_feature(memory_sanitizer)
#define JUZI_TEST_SANITIZER_BUILD 1
#endif
#endif

#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
#ifndef JUZI_TEST_SANITIZER_BUILD
#define JUZI_TEST_SANITIZER_BUILD 1
#endif
#endif

#ifndef JUZI_TEST_SANITIZER_BUILD
#define JUZI_TEST_SANITIZER_BUILD 0
#endif

#if !JUZI_TEST_SANITIZER_BUILD && defined(__GLIBC__)
#define JUZI_TEST_INTERPOSE_MALLOC 1
#else
#define JUZI_TEST_INTERPOSE_MALLOC 0
#endif

#if JUZI_TEST_INTERPOSE_MALLOC
// The real glibc allocator entry points, used by the interposed malloc family below.
extern "C"
{
    void* __libc_malloc (std::size_t) noexcept;
    void* __libc_calloc (std::size_t, std::size_t) noexcept;
    void* __libc_realloc (void*, std::size_t) noexcept;
    void __libc_free (void*) noexcept;
}
#endif

namespace
{

struct ThreadCounters
{
    bool enabled = false;
    std::size_t allocations = 0;
    std::size_t deallocations = 0;
};

// Constant-initialised, so reading it never allocates (safe inside malloc itself).
thread_local ThreadCounters counters;

inline void noteAllocation () noexcept
{
    if (counters.enabled)
        ++counters.allocations;
}

inline void noteDeallocation () noexcept
{
    if (counters.enabled)
        ++counters.deallocations;
}

#if !JUZI_TEST_SANITIZER_BUILD

void* allocate (std::size_t size)
{
#if !JUZI_TEST_INTERPOSE_MALLOC
    noteAllocation (); // otherwise counted by the interposed malloc below
#endif

    if (auto* p = std::malloc (size == 0 ? 1 : size))
        return p;

    throw std::bad_alloc ();
}

void deallocate (void* p) noexcept
{
#if !JUZI_TEST_INTERPOSE_MALLOC
    if (p != nullptr)
        noteDeallocation ();
#endif

    std::free (p);
}

void* allocateAligned (std::size_t size, std::align_val_t alignment)
{
    noteAllocation ();

    const auto align = std::max (static_cast<std::size_t> (alignment), sizeof (void*));
    const auto bytes = size == 0 ? 1 : size;

#if defined(_WIN32)
    if (auto* p = _aligned_malloc (bytes, align))
        return p;
#else
    void* p = nullptr;
    if (posix_memalign (&p, align, bytes) == 0)
        return p;
#endif

    throw std::bad_alloc ();
}

void deallocateAligned (void* p) noexcept
{
    if (p == nullptr)
        return;

    noteDeallocation ();

#if defined(_WIN32)
    _aligned_free (p);
#elif JUZI_TEST_INTERPOSE_MALLOC
    __libc_free (p); // posix_memalign() is not interposed, so bypass the counting free()
#else
    std::free (p);
#endif
}

#endif

} // namespace

#if !JUZI_TEST_SANITIZER_BUILD

// NOLINTBEGIN(misc-new-delete-overloads)
void* operator new (std::size_t size)
{
    return allocate (size);
}
void* operator new[] (std::size_t size)
{
    return allocate (size);
}
void* operator new (std::size_t size, std::align_val_t al)
{
    return allocateAligned (size, al);
}
void* operator new[] (std::size_t size, std::align_val_t al)
{
    return allocateAligned (size, al);
}

void* operator new (std::size_t size, const std::nothrow_t&) noexcept
{
    try
    {
        return allocate (size);
    }
    catch (...)
    {
        return nullptr;
    }
}

void* operator new[] (std::size_t size, const std::nothrow_t&) noexcept
{
    try
    {
        return allocate (size);
    }
    catch (...)
    {
        return nullptr;
    }
}

void* operator new (std::size_t size, std::align_val_t al, const std::nothrow_t&) noexcept
{
    try
    {
        return allocateAligned (size, al);
    }
    catch (...)
    {
        return nullptr;
    }
}

void* operator new[] (std::size_t size, std::align_val_t al, const std::nothrow_t&) noexcept
{
    try
    {
        return allocateAligned (size, al);
    }
    catch (...)
    {
        return nullptr;
    }
}

void operator delete (void* p) noexcept
{
    deallocate (p);
}
void operator delete[] (void* p) noexcept
{
    deallocate (p);
}
void operator delete (void* p, std::size_t) noexcept
{
    deallocate (p);
}
void operator delete[] (void* p, std::size_t) noexcept
{
    deallocate (p);
}
void operator delete (void* p, const std::nothrow_t&) noexcept
{
    deallocate (p);
}
void operator delete[] (void* p, const std::nothrow_t&) noexcept
{
    deallocate (p);
}
void operator delete (void* p, std::align_val_t) noexcept
{
    deallocateAligned (p);
}
void operator delete[] (void* p, std::align_val_t) noexcept
{
    deallocateAligned (p);
}
void operator delete (void* p, std::size_t, std::align_val_t) noexcept
{
    deallocateAligned (p);
}
void operator delete[] (void* p, std::size_t, std::align_val_t) noexcept
{
    deallocateAligned (p);
}
void operator delete (void* p, std::align_val_t, const std::nothrow_t&) noexcept
{
    deallocateAligned (p);
}
void operator delete[] (void* p, std::align_val_t, const std::nothrow_t&) noexcept
{
    deallocateAligned (p);
}
// NOLINTEND(misc-new-delete-overloads)

#endif

#if JUZI_TEST_INTERPOSE_MALLOC

// glibc lets an executable interpose the malloc family; forward to the real implementation.
extern "C"
{
    void* malloc (std::size_t size) noexcept
    {
        noteAllocation ();
        return __libc_malloc (size);
    }

    void* calloc (std::size_t count, std::size_t size) noexcept
    {
        noteAllocation ();
        return __libc_calloc (count, size);
    }

    void* realloc (void* p, std::size_t size) noexcept
    {
        noteAllocation ();
        return __libc_realloc (p, size);
    }

    void free (void* p) noexcept
    {
        if (p != nullptr)
            noteDeallocation ();

        __libc_free (p);
    }
}

#endif

namespace juzi::test
{

ScopedAllocationCounter::ScopedAllocationCounter () noexcept
    : allocationsAtStart (counters.allocations), deallocationsAtStart (counters.deallocations),
      wasCounting (counters.enabled)
{
    counters.enabled = true;
}

ScopedAllocationCounter::~ScopedAllocationCounter () noexcept
{
    counters.enabled = wasCounting;
}

std::size_t ScopedAllocationCounter::getNumAllocations () const noexcept
{
    return counters.allocations - allocationsAtStart;
}

std::size_t ScopedAllocationCounter::getNumDeallocations () const noexcept
{
    return counters.deallocations - deallocationsAtStart;
}

bool ScopedAllocationCounter::isSupported () noexcept
{
    return !JUZI_TEST_SANITIZER_BUILD;
}

bool ScopedAllocationCounter::countsMallocFamily () noexcept
{
    return JUZI_TEST_INTERPOSE_MALLOC != 0;
}

} // namespace juzi::test

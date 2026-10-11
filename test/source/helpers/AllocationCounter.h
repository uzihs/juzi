#pragma once

#include <cstddef>

namespace juzi::test
{

// Counts heap allocations and deallocations made by the calling thread while an instance is
// alive. Used to prove that the audio callback is real-time safe.
//
// AllocationCounter.cpp replaces every global operator new/delete. On glibc it also interposes
// malloc/calloc/realloc/free, which catches JUCE containers (HeapBlock, AudioBuffer, MidiBuffer)
// that bypass operator new. Sanitizer builds install their own allocator, so counting is
// switched off there (see isSupported()).
class ScopedAllocationCounter
{
public:
    ScopedAllocationCounter () noexcept;
    ~ScopedAllocationCounter () noexcept;

    std::size_t getNumAllocations () const noexcept;
    std::size_t getNumDeallocations () const noexcept;

    static bool isSupported () noexcept;
    static bool countsMallocFamily () noexcept;

    ScopedAllocationCounter (const ScopedAllocationCounter&) = delete;
    ScopedAllocationCounter& operator= (const ScopedAllocationCounter&) = delete;
    ScopedAllocationCounter (ScopedAllocationCounter&&) = delete;
    ScopedAllocationCounter& operator= (ScopedAllocationCounter&&) = delete;

private:
    std::size_t allocationsAtStart = 0;
    std::size_t deallocationsAtStart = 0;
    bool wasCounting = false;
};

} // namespace juzi::test

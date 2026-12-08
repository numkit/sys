#pragma once
// include/numkit/sys/parallel_for.hpp
//
// `parallel_for(n, threshold, fn)` — call `fn(start, end)` over a
// non-overlapping cover of [0, n), with tuned per-kernel thresholds.

#include <keel/core.h>

#if defined(NUMKIT_WITH_THREADS)
#include <keel/thread_pool.h>
#endif

namespace numkit::detail {

inline constexpr keel::usize kElementwiseThreshold      =  16u * 1024u;
#if defined(__EMSCRIPTEN__)
inline constexpr keel::usize kCheapElementwiseThreshold = 4u * 1024u * 1024u;
#else
inline constexpr keel::usize kCheapElementwiseThreshold =     256u * 1024u;
#endif
inline constexpr keel::usize kTranscendentalThreshold   =   4u * 1024u;

#if defined(__EMSCRIPTEN__)
inline constexpr keel::usize kSimdInlineThreshold = 0u;
#else
inline constexpr keel::usize kSimdInlineThreshold = 256u * 1024u;
#endif

inline constexpr keel::u32 kElementwiseMaxWorkers = 6u;

template <typename F>
inline void parallel_for(keel::usize n, keel::usize threshold, F &&fn,
                         keel::u32 max_workers = 0u)
{
#if defined(NUMKIT_WITH_THREADS)
    keel::parallel_for(n, threshold, keel::forward<F>(fn), max_workers);
#else
    (void)threshold;
    (void)max_workers;
    if (n > 0u)
        fn(keel::as<keel::usize>(0u), n);
#endif
}

} // namespace numkit::detail

namespace numkit::sys {

using ::numkit::detail::kCheapElementwiseThreshold;
using ::numkit::detail::kElementwiseMaxWorkers;
using ::numkit::detail::kElementwiseThreshold;
using ::numkit::detail::kSimdInlineThreshold;
using ::numkit::detail::kTranscendentalThreshold;
using ::numkit::detail::parallel_for;

} // namespace numkit::sys

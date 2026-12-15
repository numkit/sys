#pragma once
// include/numkit/sys/rng_context.hpp
//
// RngContext — the seedable random-number session state delegating to
// keel::random::SessionRng. Owns one reference-style MT19937 stream plus
// legacy v4/v5 generators and the rng() control surface.

#include <keel/arena.h>
#include <keel/array.h>
#include <keel/complex.h>
#include <keel/core.h>
#include <keel/format.h>
#include <keel/memory.h>
#include <keel/random.h>
#include <keel/ref.h>

#include <numkit/value/argcheck.hpp>
#include <numkit/value/dims_args.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/transform.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/coercions.hpp>

namespace numkit::sys {

class RngContext
{
public:
    // ── UniformRandomBitGenerator surface ──────────────────────────────────
    using result_type = keel::random::SessionRng::result_type;
    static constexpr result_type min() noexcept { return keel::random::SessionRng::min(); }
    static constexpr result_type max() noexcept { return keel::random::SessionRng::max(); }
    result_type operator()() noexcept { return stream_.next_u32(); }

    /// Canonical 53-bit double in (0, 1) — what `rand` uses under `'twister'`.
    keel::f64 genRes53() noexcept { return stream_.next_res53(); }

    /// Session-aware uniform in (0, 1): v4 or v5 in legacy mode, else genRes53().
    keel::f64 nextUniform() noexcept { return stream_.next_uniform(); }

    /// Hook for keel::random::uniform_f64(rng) so generic samplers draw from the active stream.
    keel::f64 next_f64() noexcept { return stream_.next_f64(); }

    /// Session-aware standard normal N(0, 1).
    keel::f64 nextNormal() noexcept;

    /// Fill `dst` with N(0, sigma^2) draws from the session normal stream.
    void fillNormal(keel::MutArrayRef<keel::f64> dst, keel::f64 sigma = 1.0) noexcept;
    /// Fill `dst` with independent (re, im) ~ N(0, sigma^2) draws per element.
    void fillComplexNormal(keel::MutArrayRef<keel::c64> dst, keel::f64 sigma = 1.0) noexcept;
    /// Fill `dst` with session-aware uniform U(0, 1) draws.
    void fillUniform(keel::MutArrayRef<keel::f64> dst) noexcept;
    /// Fill `dst` with canonical 53-bit MT19937 uniforms in (0, 1).
    void fillRes53(keel::MutArrayRef<keel::f64> dst) noexcept;
    /// Fill `dst` using a fresh local MT19937 seeded with `seed` (53-bit uniforms).
    static void fillRes53Seeded(keel::u32 seed, keel::MutArrayRef<keel::f64> dst) noexcept;
    /// Fill `dst` with CN(0, 1): all real components drawn first, then all imaginary components.
    void fillRayleighCN01(keel::MutArrayRef<keel::c64> dst) noexcept;

    // ── reference engine rng() control ────────────────────────────────────
    /// Seed the stream. `seed == 0` == `rng('default')`.
    void seed(keel::u64 s) noexcept { stream_.seed(s); }
    /// `rng('shuffle')` — seed from OS/monotonic entropy.
    void shuffle() noexcept;
    /// `s = rng()` — capture the stream state as a struct (.Type / .State).
    Value state(keel::Allocator *mr = nullptr) const;
    /// `rng(s)` — restore a state struct captured by state().
    void restore(const Value &s);

    // ── Legacy v4 & v5 generators ─────────────────────────────────────────
    void enterLegacyMode() noexcept { stream_.enter_legacy_mode(); }
    void setLegacyV4Rand(keel::u64 s) noexcept { stream_.set_legacy_v4_rand(s); }
    void setLegacyV4Randn(keel::u64 s) noexcept { stream_.set_legacy_v4_randn(s); }
    void setLegacyV4(keel::u64 s) noexcept { stream_.set_legacy_v4(s); }
    void setLegacyTwisterRand(keel::u64 s) noexcept { stream_.set_legacy_twister_rand(s); }
    void setLegacyTwisterRandState(const keel::u32 st[keel::random::Mt19937::kStateSize],
                                   keel::i32 idx) noexcept
    {
        stream_.set_legacy_twister_rand_state(
            keel::ArrayRef<keel::u32>(st, keel::random::Mt19937::kStateSize), idx);
    }
    void setLegacyV5Rand(keel::u64 s) noexcept { stream_.set_legacy_v5_rand(s); }
    void setLegacyV5RandState(const keel::f64 z[32], keel::usize idx,
                              keel::f64 borrow, keel::u32 j) noexcept
    {
        stream_.set_legacy_v5_rand_state(keel::ArrayRef<keel::f64>(z, 32u), idx, borrow, j);
    }
    void setLegacyV5Randn(keel::u64 s) noexcept { stream_.set_legacy_v5_randn(s); }
    void setLegacyV5RandnState(keel::u32 icng, keel::u32 jsr) noexcept
    {
        stream_.set_legacy_v5_randn_state(icng, jsr);
    }

    keel::u64 legacySeed() const noexcept { return stream_.legacy_rand_seed(); }
    keel::u64 legacyRandSeed() const noexcept { return stream_.legacy_rand_seed(); }
    keel::u64 legacyRandnSeed() const noexcept { return stream_.legacy_randn_seed(); }
    keel::u32 v5RandnIcng() const noexcept { return stream_.v5_randn_icng(); }
    keel::u32 v5RandnJsr() const noexcept { return stream_.v5_randn_jsr(); }
    bool legacyV4() const noexcept { return stream_.legacy_v4(); }
    keel::f64 v4Uniform() noexcept { return stream_.v4_uniform(); }
    keel::f64 v5Uniform() noexcept { return stream_.v5_uniform(); }
    const keel::f64 *v5SwbZ() const noexcept { return stream_.v5_swb_z().data(); }
    keel::usize v5SwbIdx() const noexcept { return stream_.v5_swb_idx(); }
    keel::f64 v5SwbBorrow() const noexcept { return stream_.v5_swb_borrow(); }
    keel::u32 v5SwbJ() const noexcept { return stream_.v5_swb_j(); }
    keel::f64 v4RandnUniform() noexcept { return stream_.v4_randn_uniform(); }
    keel::f64 v4Normal() noexcept { return stream_.v4_normal(); }
    keel::f64 v5Normal() noexcept;

    void getTwisterState(keel::u32 out[keel::random::Mt19937::kStateSize],
                         keel::i32 &outIndex) const noexcept
    {
        const auto res = stream_.mt().get_state(
            keel::MutArrayRef<keel::u32>(out, keel::random::Mt19937::kStateSize));
        outIndex = res.is_ok() ? keel::as<keel::i32>(*res) : 0;
    }

    /// Underlying MT19937 / SessionRng accessors.
    keel::random::Mt19937 &engine() noexcept { return stream_.mt(); }
    const keel::random::Mt19937 &engine() const noexcept { return stream_.mt(); }
    keel::random::SessionRng &session() noexcept { return stream_; }
    const keel::random::SessionRng &session() const noexcept { return stream_; }

private:
    keel::random::SessionRng stream_{};
};

/// Parse distribution-style RNG size arguments into canonical N-D dims (>= 2 axes, trailing ones stripped).
[[nodiscard]] inline keel::Array<keel::usize> parseRngDims(keel::ArrayRef<Value> sizeArgs,
                                                           keel::StringRef fn,
                                                           keel::Allocator *mr = nullptr)
{
    keel::Array<keel::usize> dims(mr);
    if (sizeArgs.empty()) {
        dims.push_back(1u);
        dims.push_back(1u);
        return dims;
    }
    const Value &a0 = sizeArgs[0];
    if (a0.numel() > 1u) {
        if (sizeArgs.size() > 1u) {
            throw Error(keel::format("{}: too many input arguments — a size vector "
                                     "cannot be followed by additional size inputs.", fn),
                        0, 0, fn, "", keel::format("numkit:{}:maxnargin", fn));
        }
        argcheck::arrayDimReal(a0, fn);
        keel::ArenaTemp scratch = keel::get_scratch(mr);
        const auto sv = coerce::viewDouble(a0, scratch);
        dims.reserve(sv.size());
        for (keel::f64 x : sv)
            dims.push_back(argcheck::arrayDim(x, fn));
    } else if (sizeArgs.size() == 1u) {
        const keel::usize n = a0.isEmpty() ? 0u : argcheck::arrayDim(a0, fn);
        dims.push_back(n);
        dims.push_back(n);
    } else {
        dims.reserve(sizeArgs.size());
        for (const Value &arg : sizeArgs) {
            if (arg.isEmpty()) dims.push_back(0u);
            else dims.push_back(argcheck::arrayDim(arg, fn));
        }
    }
    stripTrailingOnes(dims);
    return dims;
}

namespace detail_rng {

template <keel::usize K, typename SampleFn, keel::usize... Is>
inline void fillRngSampleTuple(RngContext &rng, SampleFn sampleScalar,
                               const keel::f64 *const (&ptrs)[K],
                               const keel::usize (&numels)[K],
                               keel::f64 *dst, keel::usize total,
                               ::numkit::detail_transform::IdxSeq<Is...>)
{
    for (keel::usize i = 0u; i < total; ++i)
        dst[i] = sampleScalar(rng, ptrs[Is][numels[Is] == 1u ? 0u : i]...);
}

} // namespace detail_rng

/// Sample scalar or parameter-broadcasted N-D DOUBLE random variates from `RngContext`.
template <typename SampleFn, typename... Params>
    requires (sizeof...(Params) >= 1u)
[[nodiscard]] inline Value sampleRngSameNumel(RngContext &rng, SampleFn sampleScalar,
                                              keel::ArrayRef<Value> sizeArgs,
                                              keel::Allocator *mr,
                                              keel::StringRef fn,
                                              const Params &... params)
{
    const Value *pv[sizeof...(Params)] = {&params...};
    const keel::usize numels[sizeof...(Params)] = {params.numel()...};
    bool anySingle = false;
    bool allScalar = true;
    keel::usize nMax = 0u;
    const Value *ref = pv[0];
    for (keel::usize k = 0u; k < sizeof...(Params); ++k) {
        if (!pv[k]->isNumeric() && !pv[k]->isLogical()) {
            throw Error(keel::format("{}: parameters must be numeric", fn),
                        0, 0, fn, "", keel::format("numkit:{}:type", fn));
        }
        if (pv[k]->type() == ValueType::SINGLE) anySingle = true;
        if (numels[k] != 1u) allScalar = false;
        if (numels[k] > nMax) {
            nMax = numels[k];
            ref = pv[k];
        }
    }
    if (allScalar && sizeArgs.empty())
        return coerce::narrowDoubleToSingleIf(Value::scalar(sampleScalar(rng, params.toScalar()...), mr), anySingle, mr);

    if (sizeArgs.empty()) {
        for (keel::usize k = 0u; k < sizeof...(Params); ++k) {
            if (numels[k] == 0u)
                return Value::forDims(pv[k]->dims(), anySingle ? ValueType::SINGLE : ValueType::DOUBLE, mr);
        }
    }

    Dims targetDims = ref->dims();
    if (!sizeArgs.empty()) {
        const auto parsed = parseRngDims(sizeArgs, fn, mr);
        targetDims = Dims(parsed.data(), keel::as<keel::i32>(parsed.size()));
    }
    const keel::usize total = targetDims.numel();
    for (keel::usize k = 0u; k < sizeof...(Params); ++k) {
        if (numels[k] != 1u && numels[k] != total) {
            throw Error(keel::format("{}: Non-scalar arguments must match in size.", fn),
                        0, 0, fn, "", keel::format("numkit:{}:size", fn));
        }
    }

    Value out = Value::forDimsUninit(targetDims, ValueType::DOUBLE, mr);
    if (total == 0u) return anySingle ? Value::forDims(targetDims, ValueType::SINGLE, mr) : out;
    keel::f64 *od = out.dataMut<keel::f64>();
    if (allScalar) {
        auto packAndFill = [&](auto... scalars) {
            for (keel::usize i = 0u; i < total; ++i)
                od[i] = sampleScalar(rng, scalars...);
        };
        packAndFill(params.toScalar()...);
        return coerce::narrowDoubleToSingleIf(out, anySingle, mr);
    }
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    const keel::f64 *ptrs[sizeof...(Params)] = {coerce::viewDouble(params, scratch).data()...};
    detail_rng::fillRngSampleTuple<sizeof...(Params)>(
        rng, sampleScalar, ptrs, numels, od, total,
        ::numkit::detail_transform::MakeIdxSeq<sizeof...(Params)>{});
    return coerce::narrowDoubleToSingleIf(out, anySingle, mr);
}

} // namespace numkit::sys

namespace numkit {
using sys::RngContext;
} // namespace numkit

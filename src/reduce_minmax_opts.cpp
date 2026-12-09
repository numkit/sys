// src/reduce_minmax_opts.cpp
//
// Binary min/max, option-aware min/max (vecdim/all/omitnan/includenan/linear),
// and option-aware bounds().

#include <keel/complex.h>
#include <keel/core.h>
#include <keel/format.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/small_array.h>
#include <keel/string.h>
#include <keel/tuple.h>
#include <keel/vmath.h>

#include <numkit/sys/coercions.hpp>
#include <numkit/sys/datafun.hpp>
#include <numkit/sys/reductions.hpp>
#include <numkit/sys/tensor_dispatch.hpp>
#include <numkit/value/argcheck.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/value_factory.hpp>
#include <numkit/value/vecdim.hpp>

namespace numkit::sys {
namespace {

template <bool IsMax>
inline bool complexBetter(keel::c64 v, keel::c64 best, bool allReal) noexcept
{
    if (allReal)
        return IsMax ? (v.real() > best.real()) : (v.real() < best.real());
    return IsMax ? complexMagAngleLess(best, v) : complexMagAngleLess(v, best);
}

template <bool IsMax>
inline keel::c64 complexMinMaxPick(keel::c64 a, keel::c64 b, bool omitNan)
{
    const bool aNan = keel::is_nan(a.real()) || keel::is_nan(a.imag());
    const bool bNan = keel::is_nan(b.real()) || keel::is_nan(b.imag());
    if (omitNan) {
        if (aNan && bNan) return a;
        if (aNan) return b;
        if (bNan) return a;
    } else {
        if (aNan) return a;
        if (bNan) return b;
    }
    return complexBetter<IsMax>(a, b, false) ? a : b;
}

template <bool IsMax>
Value complexBinaryMinMax(const Value &a, const Value &b, bool omitNan, keel::Allocator *p)
{
    return elementwiseComplex(a, b,
        [omitNan](keel::c64 x, keel::c64 y) { return complexMinMaxPick<IsMax>(x, y, omitNan); }, p);
}

Value tryFastBinaryDoubleMinMax(const Value &a, const Value &b, bool isMax, keel::Allocator *p)
{
    const bool aDblArr = (a.type() == ValueType::DOUBLE && !a.isScalar() && a.numel() > 1u);
    const bool bDblArr = (b.type() == ValueType::DOUBLE && !b.isScalar() && b.numel() > 1u);
    const bool aScal   = ((a.type() == ValueType::DOUBLE || a.type() == ValueType::LOGICAL) && a.isScalar());
    const bool bScal   = ((b.type() == ValueType::DOUBLE || b.type() == ValueType::LOGICAL) && b.isScalar());

    if (aDblArr && bDblArr && a.dims() == b.dims()) {
        auto out = createLikeUninit(a, ValueType::DOUBLE, p);
        keel::vmath::minmax_binary(a.doubleData(), 1u, b.doubleData(), 1u,
                                   out.doubleDataMut(), a.numel(), isMax, true);
        return out;
    }
    if (aDblArr && bScal) {
        auto out = createLikeUninit(a, ValueType::DOUBLE, p);
        const keel::f64 sb = b.toScalar();
        keel::vmath::minmax_binary(a.doubleData(), 1u, &sb, 0u,
                                   out.doubleDataMut(), a.numel(), isMax, true);
        return out;
    }
    if (aScal && bDblArr) {
        auto out = createLikeUninit(b, ValueType::DOUBLE, p);
        const keel::f64 sa = a.toScalar();
        keel::vmath::minmax_binary(&sa, 0u, b.doubleData(), 1u,
                                   out.doubleDataMut(), b.numel(), isMax, true);
        return out;
    }
    return Value();
}

inline keel::String lowercaseCharArg(const Value &v)
{
    keel::String s = v.toString();
    s.to_ascii_lower_in_place();
    return s;
}

keel::usize stripTrailingMaxMinFlags(keel::ArrayRef<Value> opts, bool &omitNan, bool &linear)
{
    omitNan = true;
    linear = false;
    keel::usize n = opts.size();
    while (n >= 1u && opts[n - 1u].type() == ValueType::CHAR) {
        const keel::String s = lowercaseCharArg(opts[n - 1u]);
        if (s == "omitnan")    { omitNan = true;  --n; continue; }
        if (s == "includenan") { omitNan = false; --n; continue; }
        if (s == "linear")     { linear = true;   --n; continue; }
        break;
    }
    return n;
}

Value toLinearMaxMinIndex(const Value &idx, const Value &a0,
                          keel::ArrayRef<keel::i32> redDims, keel::Allocator *)
{
    if (idx.isEmpty()) return idx;
    const keel::i32 nd = keel::max(2, a0.dims().ndim());
    keel::SmallArray<keel::u8, 16> listed(keel::as<keel::usize>(nd) + 1u, keel::u8{0u});
    for (keel::i32 d : redDims)
        if (d >= 1 && d <= nd)
            listed[keel::as<keel::usize>(d)] = 1u;

    keel::SmallArray<keel::Pair<keel::usize, keel::usize>, 8> nonListedDims;
    keel::SmallArray<keel::Pair<keel::usize, keel::usize>, 8> listedDims;
    keel::usize stride = 1u;
    for (keel::i32 d = 1; d <= nd; ++d) {
        const keel::usize sz = (d <= a0.dims().ndim()) ? a0.dims().dim(d - 1) : 1u;
        if (listed[keel::as<keel::usize>(d)])
            listedDims.emplace_back(sz, stride);
        else
            nonListedDims.emplace_back(sz, stride);
        stride *= sz;
    }

    Value out = idx;
    keel::f64 *dst = out.doubleDataMut();
    const keel::usize total = out.numel();
    for (keel::usize q = 0u; q < total; ++q) {
        const keel::f64 v = dst[q];
        if (!keel::is_finite(v) || v < 1.0) continue;
        const keel::usize k = keel::as<keel::usize>(v) - 1u;
        keel::usize remQ = q, baseOff = 0u;
        for (const auto &[dimSz, st] : nonListedDims) {
            const keel::usize coord = (dimSz > 0u) ? (remQ % dimSz) : 0u;
            remQ = (dimSz > 0u) ? (remQ / dimSz) : 0u;
            baseOff += coord * st;
        }
        keel::usize remK = k, redOff = 0u;
        for (const auto &[dimSz, st] : listedDims) {
            const keel::usize coord = (dimSz > 0u) ? (remK % dimSz) : 0u;
            remK = (dimSz > 0u) ? (remK / dimSz) : 0u;
            redOff += coord * st;
        }
        dst[q] = keel::as<keel::f64>(1u + baseOff + redOff);
    }
    return out;
}

template <bool IsMax>
Value binaryIncludeNanReal(const Value &a, const Value &b, keel::Allocator *mr)
{
    Value r = IsMax ? max(a, b, mr) : min(a, b, mr);
    if (a.isComplex() || b.isComplex()) return r;
    if ((a.type() != ValueType::DOUBLE && a.type() != ValueType::SINGLE)
        && (b.type() != ValueType::DOUBLE && b.type() != ValueType::SINGLE))
        return r;
    const auto &od = r.dims();
    const keel::usize total = r.numel();
    if (total == 0u) return r;
    auto hasNanAt = [](const Value &v, const Dims &outDims, keel::usize lin) -> bool {
        if (v.type() != ValueType::DOUBLE && v.type() != ValueType::SINGLE) return false;
        if (v.isScalar()) return keel::is_nan(v.toScalar());
        if (v.dims() == outDims) {
            return (v.type() == ValueType::DOUBLE)
                ? keel::is_nan(v.doubleData()[lin])
                : keel::is_nan(v.singleData()[lin]);
        }
        keel::usize rem = lin, off = 0u, stride = 1u;
        const keel::i32 nd = outDims.ndim();
        for (keel::i32 d = 0; d < nd; ++d) {
            const keel::usize osz = outDims.dim(d);
            const keel::usize coord = (osz > 0u) ? (rem % osz) : 0u;
            rem = (osz > 0u) ? (rem / osz) : 0u;
            const keel::usize vsz = (d < v.dims().ndim()) ? v.dims().dim(d) : 1u;
            if (vsz > 1u) off += coord * stride;
            stride *= vsz;
        }
        return (v.type() == ValueType::DOUBLE)
            ? keel::is_nan(v.doubleData()[off])
            : keel::is_nan(v.singleData()[off]);
    };
    if (r.type() == ValueType::DOUBLE) {
        keel::f64 *dst = r.doubleDataMut();
        const keel::f64 qnan = keel::Limits<keel::f64>::quiet_nan();
        for (keel::usize i = 0u; i < total; ++i)
            if (hasNanAt(a, od, i) || hasNanAt(b, od, i)) dst[i] = qnan;
    } else if (r.type() == ValueType::SINGLE) {
        keel::f32 *dst = r.singleDataMut();
        const keel::f32 qnan = keel::Limits<keel::f32>::quiet_nan();
        for (keel::usize i = 0u; i < total; ++i)
            if (hasNanAt(a, od, i) || hasNanAt(b, od, i)) dst[i] = qnan;
    }
    return r;
}

template <bool IsMax>
void minMaxMultiOptsImpl(const Value &first, keel::ArrayRef<Value> opts,
                         keel::MutArrayRef<Value> outs, const char *fn,
                         keel::Allocator *mr)
{
    if (opts.size() > 4u)
        argcheck::checkNargin(1u + opts.size(), 1u, 5u, fn);

    bool omitNan = false, linear = false;
    const keel::usize n = stripTrailingMaxMinFlags(opts, omitNan, linear);

    const Value a0 = first.isChar() ? toDoubleArray(first, mr) : first;
    if (n >= 1u && !opts[0].isEmpty()) {
        const Value a1 = opts[0].isChar() ? toDoubleArray(opts[0], mr) : opts[0];
        if (!outs.empty()) {
            if constexpr (IsMax)
                outs[0] = omitNan ? maxOmitNanBinary(a0, a1, mr) : binaryIncludeNanReal<true>(a0, a1, mr);
            else
                outs[0] = omitNan ? minOmitNanBinary(a0, a1, mr) : binaryIncludeNanReal<false>(a0, a1, mr);
        }
        return;
    }

    auto runUnary = [&](const Value &in, keel::i32 d) -> keel::Tuple<Value, Value> {
        if constexpr (IsMax)
            return omitNan ? maxOmitNan(in, d, mr) : max(in, d, mr);
        else
            return omitNan ? minOmitNan(in, d, mr) : min(in, d, mr);
    };

    for (keel::usize i = 0u; i < n; ++i) {
        if (opts[i].type() == ValueType::CHAR && lowercaseCharArg(opts[i]) == "all") {
            Value flat = a0.reshapeDims(Dims(a0.numel(), 1u), mr);
            auto [v, ix] = runUnary(flat, 0);
            if (!outs.empty()) outs[0] = keel::move(v);
            if (outs.size() > 1u) outs[1] = keel::move(ix);
            return;
        }
    }

    keel::i32 dim = 0;
    keel::SmallArray<keel::i32, 8> vecdimSet;
    if (n >= 2u && !opts[1].isEmpty()) {
        if (opts[1].numel() > 1u) vecdimSet = vecdim::parseDimSet(opts[1], fn);
        else dim = argcheck::dimArg(opts[1], fn);
    }
    if (!vecdimSet.empty()) {
        if (outs.size() > 1u && !linear)
            throw Error(keel::format("{}: returning two outputs with a dimension "
                                     "vector requires the 'linear' option", fn),
                        0, 0, fn, "", keel::format_small<96>("numkit:{}:vecdimLinear", fn));
        Value c = vecdim::collapseDims(a0, vecdimSet, mr);
        auto [val, idx] = runUnary(c, keel::as<keel::i32>(c.dims().ndim()));
        if (!outs.empty())
            outs[0] = vecdim::expandReduced(keel::move(val), a0, vecdimSet, mr);
        if (outs.size() > 1u) {
            Value linIdx = toLinearMaxMinIndex(idx, a0, vecdimSet, mr);
            outs[1] = vecdim::expandReduced(keel::move(linIdx), a0, vecdimSet, mr);
        }
        return;
    }

    auto [val, idx] = runUnary(a0, dim);
    if (!outs.empty()) outs[0] = keel::move(val);
    if (outs.size() > 1u) {
        if (linear) {
            const keel::i32 effDim = (dim > 0) ? dim : keel::max(1, firstNonSingletonDim(a0));
            const keel::i32 redArr[1] = {effDim};
            outs[1] = toLinearMaxMinIndex(idx, a0, keel::ArrayRef<keel::i32>(redArr, 1u), mr);
        } else {
            outs[1] = keel::move(idx);
        }
    }
}

} // namespace

Value max(const Value &a, const Value &b, keel::Allocator *mr)
{
    keel::Allocator *p = mr;
    if (a.isComplex() || b.isComplex()) return complexBinaryMinMax<true>(a, b, false, p);
    auto fn = [](keel::f64 aa, keel::f64 bb) noexcept { return keel::fmax(aa, bb); };
    { Value fast = tryFastBinaryDoubleMinMax(a, b, true, p); if (!fast.isUnset()) return fast; }
    {
        auto r = dispatchIntegerBinaryOp(a, b, [](auto x, auto y) {
            using T = decltype(x);
            if constexpr (keel::IsFloatingPoint<T>) return keel::fmax(x, y);
            else return x > y ? x : y;
        }, p);
        if (!r.isUnset()) return r;
    }
    return elementwiseDouble(a, b, fn, p);
}

Value min(const Value &a, const Value &b, keel::Allocator *mr)
{
    keel::Allocator *p = mr;
    if (a.isComplex() || b.isComplex()) return complexBinaryMinMax<false>(a, b, false, p);
    auto fn = [](keel::f64 aa, keel::f64 bb) noexcept { return keel::fmin(aa, bb); };
    { Value fast = tryFastBinaryDoubleMinMax(a, b, false, p); if (!fast.isUnset()) return fast; }
    {
        auto r = dispatchIntegerBinaryOp(a, b, [](auto x, auto y) {
            using T = decltype(x);
            if constexpr (keel::IsFloatingPoint<T>) return keel::fmin(x, y);
            else return x < y ? x : y;
        }, p);
        if (!r.isUnset()) return r;
    }
    return elementwiseDouble(a, b, fn, p);
}

Value maxOmitNanBinary(const Value &a, const Value &b, keel::Allocator *mr)
{
    keel::Allocator *p = mr;
    if (a.isComplex() || b.isComplex()) return complexBinaryMinMax<true>(a, b, true, p);
    auto fn = [](keel::f64 aa, keel::f64 bb) noexcept {
        if (keel::is_nan(aa)) return bb;
        if (keel::is_nan(bb)) return aa;
        return keel::max(aa, bb);
    };
    { Value fast = tryFastBinaryDoubleMinMax(a, b, true, p); if (!fast.isUnset()) return fast; }
    {
        auto r = dispatchIntegerBinaryOp(a, b, [](auto x, auto y) {
            using T = decltype(x);
            if constexpr (keel::IsFloatingPoint<T>) {
                if (keel::is_nan(x)) return y;
                if (keel::is_nan(y)) return x;
            }
            return x > y ? x : y;
        }, p);
        if (!r.isUnset()) return r;
    }
    return elementwiseDouble(a, b, fn, p);
}

Value minOmitNanBinary(const Value &a, const Value &b, keel::Allocator *mr)
{
    keel::Allocator *p = mr;
    if (a.isComplex() || b.isComplex()) return complexBinaryMinMax<false>(a, b, true, p);
    auto fn = [](keel::f64 aa, keel::f64 bb) noexcept {
        if (keel::is_nan(aa)) return bb;
        if (keel::is_nan(bb)) return aa;
        return keel::min(aa, bb);
    };
    { Value fast = tryFastBinaryDoubleMinMax(a, b, false, p); if (!fast.isUnset()) return fast; }
    {
        auto r = dispatchIntegerBinaryOp(a, b, [](auto x, auto y) {
            using T = decltype(x);
            if constexpr (keel::IsFloatingPoint<T>) {
                if (keel::is_nan(x)) return y;
                if (keel::is_nan(y)) return x;
            }
            return x < y ? x : y;
        }, p);
        if (!r.isUnset()) return r;
    }
    return elementwiseDouble(a, b, fn, p);
}

void max(const Value &a, keel::ArrayRef<Value> opts, keel::MutArrayRef<Value> outs, keel::Allocator *mr)
{
    minMaxMultiOptsImpl<true>(a, opts, outs, "max", mr);
}

void min(const Value &a, keel::ArrayRef<Value> opts, keel::MutArrayRef<Value> outs, keel::Allocator *mr)
{
    minMaxMultiOptsImpl<false>(a, opts, outs, "min", mr);
}

} // namespace numkit::sys

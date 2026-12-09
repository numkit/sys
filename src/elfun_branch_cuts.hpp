// src/elfun_branch_cuts.hpp
//
// Principal branch-cut helpers and vmath broadcast helpers for elfun TUs.
#pragma once

#include <keel/complex.h>
#include <keel/core.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/vmath.h>

#include <numkit/sys/broadcast.hpp>
#include <numkit/sys/tensor_dispatch.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/value_factory.hpp>

namespace numkit::sys::elfun_detail {

inline constexpr keel::usize kVmathBroadcastTile = 256u;
inline constexpr keel::usize kVmathBroadcastParThreshold = 8192u;

template <typename T, typename BinFn>
inline void runVmathSpan(BinFn binFn,
                         const T *pa, keel::usize stA,
                         const T *pb, keel::usize stB,
                         T *dst, keel::usize n)
{
    if (n == 0u) return;
    if (stA != 0u && stB != 0u) {
        binFn(pa, pb, dst, n);
        return;
    }
    if (stA == 0u && stB == 0u) {
        const T a0 = pa[0];
        const T b0 = pb[0];
        T out0{};
        binFn(&a0, &b0, &out0, 1u);
        for (keel::usize i = 0u; i < n; ++i) dst[i] = out0;
        return;
    }
    alignas(64) T sBuf[kVmathBroadcastTile];
    const keel::usize fillN = keel::min(n, kVmathBroadcastTile);
    if (stB == 0u) {
        const T sb = pb[0];
        for (keel::usize i = 0u; i < fillN; ++i) sBuf[i] = sb;
        for (keel::usize k = 0u; k < n; k += kVmathBroadcastTile) {
            const keel::usize len = keel::min(kVmathBroadcastTile, n - k);
            binFn(pa + k, sBuf, dst + k, len);
        }
    } else {
        const T sa = pa[0];
        for (keel::usize i = 0u; i < fillN; ++i) sBuf[i] = sa;
        for (keel::usize k = 0u; k < n; k += kVmathBroadcastTile) {
            const keel::usize len = keel::min(kVmathBroadcastTile, n - k);
            binFn(sBuf, pb + k, dst + k, len);
        }
    }
}

template <typename T, typename BinFn>
inline Value runVmathBroadcastTyped(const Value &aShape, const T *pa,
                                    const Value &bShape, const T *pb,
                                    ValueType outVT, BinFn binFn, keel::Allocator *mr)
{
    if (!aShape.isScalar() && !bShape.isScalar() && aShape.dims() == bShape.dims()) {
        if (aShape.numel() == 0u)
            return createLike(aShape, outVT, mr);
        Value r = createLikeUninit(aShape, outVT, mr);
        binFn(pa, pb, r.dataMut<T>(), aShape.numel());
        return r;
    }
    if (aShape.isEmpty() || bShape.isEmpty())
        return emptyResultForBinary(aShape, bShape, outVT, mr);

    Dims outD;
    validateBroadcastDimsOrThrow(aShape, bShape, outD, "vmathBroadcast");
    Value r = createForDimsUninit(outD, outVT, mr);
    T *dst = r.dataMut<T>();
    keel::usize bufA[Dims::kMaxRank];
    keel::usize bufB[Dims::kMaxRank];
    keel::usize bufOut[Dims::kMaxRank];
    const keel::usize nA = keel::as<keel::usize>(aShape.dims().ndim());
    const keel::usize nB = keel::as<keel::usize>(bShape.dims().ndim());
    const keel::usize nO = keel::as<keel::usize>(outD.ndim());
    aShape.dims().toPaddedArray(keel::MutArrayRef<keel::usize>(bufA, nA), 1u);
    bShape.dims().toPaddedArray(keel::MutArrayRef<keel::usize>(bufB, nB), 1u);
    outD.toPaddedArray(keel::MutArrayRef<keel::usize>(bufOut, nO), 1u);
    keel::usize parThresh = kVmathBroadcastParThreshold;
#if !defined(NUMKIT_WITH_THREADS)
    parThresh = keel::Limits<keel::usize>::kMax;
#endif
    keel::vmath::broadcast_spans_nd(
        pa, keel::ArrayRef<keel::usize>(bufA, nA),
        pb, keel::ArrayRef<keel::usize>(bufB, nB),
        dst, keel::ArrayRef<keel::usize>(bufOut, nO),
        [binFn](const T *aPtr, keel::usize sA0, const T *bPtr, keel::usize sB0, T *outPtr, keel::usize n) {
            runVmathSpan<T>(binFn, aPtr, sA0, bPtr, sB0, outPtr, n);
        },
        parThresh);
    return r;
}

template <typename F32BinFn, typename F64BinFn, typename ScalarBinFn>
inline Value dispatchRealBinarySameOrBroadcast(const Value &a, const Value &b,
                                               F32BinFn f32Bin, F64BinFn f64Bin,
                                               ScalarBinFn scalarBin, keel::Allocator *mr)
{
    if (!a.isComplex() && !b.isComplex()) {
        if (a.type() == ValueType::DOUBLE && b.type() == ValueType::DOUBLE) {
            if (a.isScalar() && b.isScalar())
                return Value::scalar(scalarBin(a.toScalar(), b.toScalar()), mr);
            return runVmathBroadcastTyped<keel::f64>(
                a, a.doubleData(), b, b.doubleData(), ValueType::DOUBLE, f64Bin, mr);
        }
        const bool aSng = (a.type() == ValueType::SINGLE);
        const bool bSng = (b.type() == ValueType::SINGLE);
        if ((aSng && bSng) ||
            (aSng && b.type() == ValueType::DOUBLE && b.isScalar()) ||
            (bSng && a.type() == ValueType::DOUBLE && a.isScalar())) {
            if (a.isScalar() && b.isScalar()) {
                Value sr = Value::matrixUninit(1u, 1u, ValueType::SINGLE, mr);
                const keel::f32 af = keel::as<keel::f32>(a.toScalar());
                const keel::f32 bf = keel::as<keel::f32>(b.toScalar());
                f32Bin(&af, &bf, sr.singleDataMut(), 1u);
                return sr;
            }
            const keel::f32 saTmp = (!aSng) ? keel::as<keel::f32>(a.toScalar()) : 0.0f;
            const keel::f32 sbTmp = (!bSng) ? keel::as<keel::f32>(b.toScalar()) : 0.0f;
            const keel::f32 *pa = aSng ? a.singleData() : &saTmp;
            const keel::f32 *pb = bSng ? b.singleData() : &sbTmp;
            return runVmathBroadcastTyped<keel::f32>(
                a, pa, b, pb, ValueType::SINGLE, f32Bin, mr);
        }
    }
    return elementwiseDouble(a, b, scalarBin, mr);
}

inline keel::c64 asinRealToComplex(keel::f64 v) noexcept
{
    if (keel::is_nan(v))       return keel::c64(v, 0.0);
    if (v >= -1.0 && v <= 1.0) return keel::c64(keel::asin(v), 0.0);
    if (v > 1.0)               return keel::c64(keel::kHalfPi, -keel::acosh(v));
    return keel::c64(-keel::kHalfPi, keel::acosh(-v));
}

inline keel::c64 acosRealToComplex(keel::f64 v) noexcept
{
    if (keel::is_nan(v))       return keel::c64(v, 0.0);
    if (v >= -1.0 && v <= 1.0) return keel::c64(keel::acos(v), 0.0);
    if (v > 1.0)               return keel::c64(0.0, keel::acosh(v));
    return keel::c64(keel::kPi, -keel::acosh(-v));
}

inline keel::c64 atanhRealToComplex(keel::f64 v) noexcept
{
    if (keel::is_nan(v))       return keel::c64(v, 0.0);
    if (v >= -1.0 && v <= 1.0) return keel::c64(keel::atanh(v), 0.0);
    return keel::c64(keel::atanh(1.0 / v), v > 0.0 ? keel::kHalfPi : -keel::kHalfPi);
}

inline keel::c64 acoshRealToComplex(keel::f64 v) noexcept
{
    if (keel::is_nan(v)) return keel::c64(v, 0.0);
    if (v >= 1.0)        return keel::c64(keel::acosh(v), 0.0);
    return keel::acosh(keel::c64(v, 0.0));
}

inline keel::c64 sqrtRealToComplex(keel::f64 v) noexcept
{
    if (keel::is_nan(v)) return keel::c64(v, 0.0);
    if (v >= 0.0)        return keel::c64(keel::sqrt(v), 0.0);
    return keel::c64(0.0, keel::sqrt(-v));
}

inline keel::c64 logRealToComplex(keel::f64 v) noexcept
{
    if (keel::is_nan(v)) return keel::c64(v, 0.0);
    if (v >= 0.0)        return keel::c64(keel::log(v), 0.0);
    return keel::c64(keel::log(-v), keel::kPi);
}

inline keel::c64 log2RealToComplex(keel::f64 v) noexcept
{
    if (keel::is_nan(v)) return keel::c64(v, 0.0);
    if (v >= 0.0)        return keel::c64(keel::log2(v), 0.0);
    return keel::log2(keel::c64(v, 0.0));
}

inline keel::c64 log10RealToComplex(keel::f64 v) noexcept
{
    if (keel::is_nan(v)) return keel::c64(v, 0.0);
    if (v >= 0.0)        return keel::c64(keel::log10(v), 0.0);
    return keel::log10(keel::c64(v, 0.0));
}

inline keel::c64 log1pRealToComplex(keel::f64 v) noexcept
{
    if (keel::is_nan(v)) return keel::c64(v, 0.0);
    if (v >= -1.0)       return keel::c64(keel::log1p(v), 0.0);
    return keel::c64(keel::log(-(1.0 + v)), keel::kPi);
}

} // namespace numkit::sys::elfun_detail

// src/reduce_sum_mean.cpp
//
// Core single-return and dim-based reductions: sum, prod, mean.

#include <keel/arena.h>
#include <keel/core.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/vmath.h>

#include <numkit/sys/datafun.hpp>
#include <numkit/sys/reductions.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/value_factory.hpp>

#include "reduce_detail.hpp"

namespace numkit::sys {
namespace {

template <typename Op>
Value reduceBasic(const Value &x, Op op, keel::f64 init, keel::Allocator *mr, bool meanMode = false)
{
    if (x.dims().ndim() == 2 && x.dims().rows() == 0u && x.dims().cols() == 0u)
        return Value::scalar(meanMode ? keel::kNaN : init, mr);

    keel::ArenaTemp scratch = keel::get_scratch(mr);
    const keel::ArrayRef<keel::f64> xv = x.viewDouble(scratch);

    if (x.dims().isVector() || x.isScalar()) {
        keel::f64 acc = init;
        for (keel::usize i = 0u; i < xv.size(); ++i)
            acc = op(acc, xv[i]);
        if (meanMode)
            acc /= keel::as<keel::f64>(xv.size());
        return Value::scalar(acc, mr);
    }

    const keel::usize R = x.dims().rows(), C = x.dims().cols();
    if (x.dims().is3D()) {
        const keel::usize P = x.dims().pages();
        const keel::i32 redDim = (R > 1u) ? 0 : (C > 1u) ? 1 : 2;
        const keel::usize outR = (redDim == 0) ? 1u : R;
        const keel::usize outC = (redDim == 1) ? 1u : C;
        const keel::usize outP = (redDim == 2) ? 1u : P;
        const keel::usize N = (redDim == 0) ? R : (redDim == 1) ? C : P;
        auto r = Value::matrix3d(outR, outC, outP, ValueType::DOUBLE, mr);
        for (keel::usize pp = 0u; pp < outP; ++pp)
            for (keel::usize c = 0u; c < outC; ++c)
                for (keel::usize rr = 0u; rr < outR; ++rr) {
                    keel::f64 acc = init;
                    for (keel::usize k = 0u; k < N; ++k) {
                        const keel::usize rIdx = (redDim == 0) ? k : rr;
                        const keel::usize cIdx = (redDim == 1) ? k : c;
                        const keel::usize pIdx = (redDim == 2) ? k : pp;
                        acc = op(acc, xv[pIdx * R * C + cIdx * R + rIdx]);
                    }
                    if (meanMode) acc /= keel::as<keel::f64>(N);
                    r.doubleDataMut()[pp * outR * outC + c * outR + rr] = acc;
                }
        return r;
    }

    auto r = Value::matrix(1u, C, ValueType::DOUBLE, mr);
    for (keel::usize c = 0u; c < C; ++c) {
        keel::f64 acc = init;
        for (keel::usize rr = 0u; rr < R; ++rr)
            acc = op(acc, xv[c * R + rr]);
        if (meanMode) acc /= keel::as<keel::f64>(R);
        r.doubleDataMut()[c] = acc;
    }
    return r;
}

inline Value allocReducedDoubleUninit(const Value &x, keel::i32 d, keel::Allocator *mr)
{
    const auto &xd = x.dims();
    const keel::i32 nd = xd.ndim();
    if (nd >= 4) {
        keel::usize shape[Dims::kMaxRank];
        for (keel::i32 i = 0; i < nd; ++i)
            shape[i] = (i + 1 == d) ? 1u : xd.dim(i);
        return Value::matrixNDUninit(shape, nd, ValueType::DOUBLE, mr);
    }
    return createMatrixUninit(outShapeForDim(x, d), ValueType::DOUBLE, mr);
}

Value tryFastSumMeanAlongDimND(const Value &x, keel::i32 d, bool isMean, keel::Allocator *mr)
{
    if (x.isEmpty() || x.isScalar() || x.dims().isVector())
        return Value();
    const keel::i32 nd = x.dims().ndim();
    if (d < 1 || d > nd)
        return Value();
    const ValueType vt = x.type();
    if (vt != ValueType::DOUBLE && vt != ValueType::SINGLE && vt != ValueType::LOGICAL)
        return Value();

    const auto ext = bnoExtentForDim(x.dims(), d);
    Value r = allocReducedDoubleUninit(x, d, mr);
    keel::f64 *dst = r.doubleDataMut();
    const keel::u32 workers = reduce_detail::reductionWorkers();

    if (vt == ValueType::DOUBLE) {
        keel::vmath::reduce_sum_mean_bno_f64(x.doubleData(), ext.B, ext.N, ext.O, isMean, false, dst, workers);
        return r;
    }
    if (vt == ValueType::SINGLE) {
        keel::vmath::reduce_sum_mean_bno_f32_to_f64(x.singleData(), ext.B, ext.N, ext.O, isMean, false, dst, workers);
        return r;
    }
    keel::vmath::reduce_sum_mean_bno_u8_to_f64(x.logicalData(), ext.B, ext.N, ext.O, isMean, dst, workers);
    return r;
}

} // namespace

Value sum(const Value &x, keel::Allocator *mr)
{
    if (x.isComplex())
        return sum(x, keel::ArrayRef<Value>{}, mr);
    if (x.isEmpty())
        return reduceBasic(x, [](keel::f64 a, keel::f64 b) { return a + b; }, 0.0, mr);
    if (x.isScalar() || x.dims().isVector()) {
        if (x.type() == ValueType::DOUBLE && x.numel() >= 64u)
            return Value::scalar(keel::vmath::sum_f64_parallel(x.doubleData(), x.numel(), reduce_detail::reductionWorkers()), mr);
        if (x.type() == ValueType::SINGLE && x.numel() >= 64u)
            return Value::scalar(keel::vmath::sum_f32_as_f64(x.singleData(), x.numel()), mr);
        return reduceBasic(x, [](keel::f64 a, keel::f64 b) { return a + b; }, 0.0, mr);
    }
    return sum(x, firstNonSingletonDim(x), mr);
}

Value sum(const Value &x, keel::i32 dim, keel::Allocator *mr)
{
    if (dim <= 0) return sum(x, mr);
    if (x.isComplex()) {
        const Value dArg = Value::scalar(keel::as<keel::f64>(dim), mr);
        return sum(x, keel::ArrayRef<Value>(&dArg, 1u), mr);
    }
    const keel::i32 d = resolveDim(x, dim, "sum");
    {
        Value fast = tryFastSumMeanAlongDimND(x, d, false, mr);
        if (!fast.isUnset()) return fast;
    }
    return applyAlongDim(x, d,
        [](keel::usize, keel::f64 *slice, keel::usize n) {
            keel::f64 acc = 0.0;
            for (keel::usize i = 0u; i < n; ++i) acc += slice[i];
            return acc;
        }, mr);
}

Value prod(const Value &x, keel::Allocator *mr)
{
    if (x.isComplex())
        return prod(x, keel::ArrayRef<Value>{}, mr);
    if (x.isEmpty() || x.isScalar() || x.dims().isVector())
        return reduceBasic(x, [](keel::f64 a, keel::f64 b) { return a * b; }, 1.0, mr);
    return prod(x, firstNonSingletonDim(x), mr);
}

Value prod(const Value &x, keel::i32 dim, keel::Allocator *mr)
{
    if (dim <= 0) return prod(x, mr);
    if (x.isComplex()) {
        const Value dArg = Value::scalar(keel::as<keel::f64>(dim), mr);
        return prod(x, keel::ArrayRef<Value>(&dArg, 1u), mr);
    }
    const keel::i32 d = resolveDim(x, dim, "prod");
    return applyAlongDim(x, d,
        [](keel::usize, keel::f64 *slice, keel::usize n) {
            keel::f64 acc = 1.0;
            for (keel::usize i = 0u; i < n; ++i) acc *= slice[i];
            return acc;
        }, mr);
}

Value mean(const Value &x, keel::Allocator *mr)
{
    if (x.isComplex())
        return mean(x, keel::ArrayRef<Value>{}, mr);
    if (x.isEmpty())
        return reduceBasic(x, [](keel::f64 a, keel::f64 b) { return a + b; }, 0.0, mr, true);
    if (x.isScalar() || x.dims().isVector()) {
        if (x.type() == ValueType::DOUBLE && x.numel() >= 64u) {
            const keel::f64 s = keel::vmath::sum_f64_parallel(x.doubleData(), x.numel(), reduce_detail::reductionWorkers());
            return Value::scalar(s / keel::as<keel::f64>(x.numel()), mr);
        }
        if (x.type() == ValueType::SINGLE && x.numel() >= 64u) {
            const keel::f64 s = keel::vmath::sum_f32_as_f64(x.singleData(), x.numel());
            return Value::scalar(s / keel::as<keel::f64>(x.numel()), mr);
        }
        return reduceBasic(x, [](keel::f64 a, keel::f64 b) { return a + b; }, 0.0, mr, true);
    }
    return mean(x, firstNonSingletonDim(x), mr);
}

Value mean(const Value &x, keel::i32 dim, keel::Allocator *mr)
{
    if (dim <= 0) return mean(x, mr);
    if (x.isComplex()) {
        const Value dArg = Value::scalar(keel::as<keel::f64>(dim), mr);
        return mean(x, keel::ArrayRef<Value>(&dArg, 1u), mr);
    }
    const keel::i32 d = resolveDim(x, dim, "mean");
    {
        Value fast = tryFastSumMeanAlongDimND(x, d, true, mr);
        if (!fast.isUnset()) return fast;
    }
    return applyAlongDim(x, d,
        [](keel::usize, keel::f64 *slice, keel::usize n) {
            keel::f64 acc = 0.0;
            for (keel::usize i = 0u; i < n; ++i) acc += slice[i];
            return acc / keel::as<keel::f64>(n);
        }, mr);
}

} // namespace numkit::sys

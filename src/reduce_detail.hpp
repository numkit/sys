// src/reduce_detail.hpp
//
// Shared typed / complex reduction helpers for sum/prod/mean TUs.
#pragma once

#include <keel/arena.h>
#include <keel/complex.h>
#include <keel/core.h>
#include <keel/format.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/string.h>
#include <keel/vmath.h>

#include <numkit/sys/reductions.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/value_factory.hpp>

namespace numkit::sys::reduce_detail {

inline keel::u32 reductionWorkers() noexcept
{
#if defined(NUMKIT_WITH_THREADS)
    return 6u;
#else
    return 1u;
#endif
}

enum class OutTypeMode { Default, Double, Native };

inline OutTypeMode parseOutTypeMode(const Value &arg, const char *fn)
{
    keel::String s = arg.toString();
    s.to_ascii_lower_in_place();
    if (s == "default") return OutTypeMode::Default;
    if (s == "double")  return OutTypeMode::Double;
    if (s == "native")  return OutTypeMode::Native;
    throw Error(keel::format("{}: unknown output type '{}'", fn, s),
                0, 0, fn, "", keel::format_small<96>("numkit:{}:outtype", fn));
}

inline ValueType resolveNativeOutType(ValueType inType, const char *fn)
{
    switch (inType) {
    case ValueType::DOUBLE: case ValueType::SINGLE:
    case ValueType::INT8:   case ValueType::INT16:  case ValueType::INT32:  case ValueType::INT64:
    case ValueType::UINT8:  case ValueType::UINT16: case ValueType::UINT32: case ValueType::UINT64:
        return inType;
    case ValueType::LOGICAL:
    case ValueType::CHAR:
        throw Error(keel::format("{}: 'native' is not defined for logical/char inputs", fn),
                    0, 0, fn, "", keel::format_small<96>("numkit:{}:nativeType", fn));
    case ValueType::COMPLEX_SINGLE:
        return ValueType::COMPLEX_SINGLE;
    case ValueType::COMPLEX:
        return ValueType::COMPLEX;
    default:
        throw Error(keel::format("{}: unsupported input type for 'native'", fn),
                    0, 0, fn, "", keel::format_small<96>("numkit:{}:type", fn));
    }
}

template <typename T>
inline T toOutT(keel::f64 v)
{
    if constexpr (keel::IsFloatingPoint<T>) {
        return keel::as<T>(v);
    } else {
        if (keel::is_nan(v)) return T{};
        v = keel::round(v);
        constexpr keel::f64 lo = keel::as<keel::f64>(keel::Limits<T>::kMin);
        constexpr keel::f64 hi = keel::as<keel::f64>(keel::Limits<T>::kMax);
        if (v < lo) return keel::Limits<T>::kMin;
        if (v > hi) return keel::Limits<T>::kMax;
        return keel::as<T>(v);
    }
}

template <typename T>
inline Value makeNativeScalar(T v, ValueType outType, keel::Allocator *mr)
{
    if (outType == ValueType::DOUBLE)
        return Value::scalar(keel::as<keel::f64>(v), mr);
    auto r = Value::matrix(1u, 1u, outType, mr);
    r.dataMut<T>()[0] = v;
    return r;
}

inline Value allocReduceOutput(const Value &x, keel::i32 redDim, ValueType outType, keel::Allocator *mr)
{
    if (x.dims().ndim() >= 4 && redDim >= 1 && redDim <= x.dims().ndim()) {
        keel::ArenaTemp scratch = keel::get_scratch(mr);
        auto shape = outShapeForDimND(x, redDim, scratch.allocator());
        return Value::matrixND(shape.data(), keel::as<keel::i32>(shape.size()), outType, mr);
    }
    return createMatrix(outShapeForDim(x, redDim), outType, mr);
}

template <typename T, typename Init, typename AccumOp, typename Finalize>
void typedReduceAlongDim(const Value &x, keel::i32 redDim, T *dst,
                         Init init, AccumOp accumOp, Finalize finalize)
{
    keel::ArenaTemp scratch = keel::get_scratch();
    const keel::ArrayRef<keel::f64> xv = x.viewDouble(scratch);
    const auto ext = bnoExtentForDim(x.dims(), redDim);
    keel::vmath::reduce_bno_op<keel::f64, T>(
        xv.data(), ext.B, ext.N, ext.O, dst, keel::usize{65536u},
        [init]() noexcept { return init; },
        accumOp,
        [sliceLen = ext.N, finalize](keel::f64 acc) noexcept { return finalize(acc, sliceLen); },
        reductionWorkers());
}

template <typename T, typename Init, typename AccumOp, typename Finalize>
Value reduceTypedAll(const Value &x, ValueType outType, keel::Allocator *mr,
                     Init init, AccumOp accumOp, Finalize finalize)
{
    if (x.isEmpty()) {
        const T v = finalize(keel::as<keel::f64>(init), 0u);
        return makeNativeScalar<T>(v, outType, mr);
    }
    if (x.isScalar() || x.dims().isVector()) {
        keel::ArenaTemp scratch = keel::get_scratch(mr);
        const keel::ArrayRef<keel::f64> xv = x.viewDouble(scratch);
        keel::f64 acc = init;
        for (keel::usize i = 0u; i < xv.size(); ++i)
            acc = accumOp(acc, xv[i]);
        return makeNativeScalar<T>(finalize(acc, xv.size()), outType, mr);
    }
    const keel::i32 redDim = firstNonSingletonDim(x);
    Value out = allocReduceOutput(x, redDim, outType, mr);
    typedReduceAlongDim<T>(x, redDim, out.dataMut<T>(), init, accumOp, finalize);
    return out;
}

template <typename T, typename Init, typename AccumOp, typename Finalize>
Value reduceTypedAlongDim(const Value &x, keel::i32 dim, ValueType outType, keel::Allocator *mr,
                          Init init, AccumOp accumOp, Finalize finalize)
{
    if (x.isEmpty() && x.dims().ndim() < 4)
        return Value::matrix(0u, 0u, outType, mr);
    if (x.isScalar() || x.dims().isVector()) {
        if (dim != firstNonSingletonDim(x)) {
            const keel::usize n = x.numel();
            if (!x.dims().isVector()) {
                if (n == 0u) return Value::matrix(0u, 0u, outType, mr);
                const keel::f64 v0 = x.isComplex() ? x.toComplexScalar().real() : x.toScalar();
                return makeNativeScalar<T>(toOutT<T>(v0), outType, mr);
            }
            Value out = createMatrix({x.dims().rows(), x.dims().cols(), 0u}, outType, mr);
            T *dst = out.dataMut<T>();
            keel::ArenaTemp scratch = keel::get_scratch(mr);
            const keel::ArrayRef<keel::f64> xv = x.viewDouble(scratch);
            for (keel::usize i = 0u; i < n; ++i)
                dst[i] = toOutT<T>(xv[i]);
            return out;
        }
        return reduceTypedAll<T>(x, outType, mr, init, accumOp, finalize);
    }
    Value out = allocReduceOutput(x, dim, outType, mr);
    typedReduceAlongDim<T>(x, dim, out.dataMut<T>(), init, accumOp, finalize);
    return out;
}

struct SumOp {
    static constexpr keel::f64 init = 0.0;
    static keel::f64 accum(keel::f64 a, keel::f64 b) { return a + b; }
    template<typename T> static T finalize(keel::f64 acc, keel::usize) { return toOutT<T>(acc); }
    static keel::c64 cInit() { return keel::c64(0.0, 0.0); }
    static keel::c64 cAccum(keel::c64 a, keel::c64 b) { return a + b; }
    static keel::c64 cFinalize(keel::c64 acc, keel::usize) { return acc; }
};
struct ProdOp {
    static constexpr keel::f64 init = 1.0;
    static keel::f64 accum(keel::f64 a, keel::f64 b) { return a * b; }
    template<typename T> static T finalize(keel::f64 acc, keel::usize) { return toOutT<T>(acc); }
    static keel::c64 cInit() { return keel::c64(1.0, 0.0); }
    static keel::c64 cAccum(keel::c64 a, keel::c64 b) { return a * b; }
    static keel::c64 cFinalize(keel::c64 acc, keel::usize) { return acc; }
};
struct MeanOp {
    static constexpr keel::f64 init = 0.0;
    static keel::f64 accum(keel::f64 a, keel::f64 b) { return a + b; }
    template<typename T> static T finalize(keel::f64 acc, keel::usize n) {
        return toOutT<T>(n == 0u ? keel::kNaN : acc / keel::as<keel::f64>(n));
    }
    static keel::c64 cInit() { return keel::c64(0.0, 0.0); }
    static keel::c64 cAccum(keel::c64 a, keel::c64 b) { return a + b; }
    static keel::c64 cFinalize(keel::c64 acc, keel::usize n) {
        return n == 0u ? keel::c64(keel::kNaN, 0.0) : acc / keel::as<keel::f64>(n);
    }
};

template <typename T, typename Init, typename AccumOp, typename Finalize>
Value reduceAllElementsScalar(const Value &x, ValueType outType, keel::Allocator *mr,
                              Init init, AccumOp accumOp, Finalize finalize)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    const keel::ArrayRef<keel::f64> xv = x.viewDouble(scratch);
    keel::f64 acc = init;
    for (keel::usize i = 0u; i < xv.size(); ++i)
        acc = accumOp(acc, xv[i]);
    return makeNativeScalar<T>(finalize(acc, xv.size()), outType, mr);
}

inline Value allocComplexReduceOutput(const Value &x, keel::i32 redDim,
                                       ValueType outType, keel::Allocator *mr)
{
    if (x.dims().ndim() >= 4 && redDim >= 1 && redDim <= x.dims().ndim()) {
        keel::ArenaTemp scratch = keel::get_scratch(mr);
        auto shape = outShapeForDimND(x, redDim, scratch.allocator());
        return Value::matrixNDUninit(shape.data(), keel::as<keel::i32>(shape.size()), outType, mr);
    }
    return createMatrixUninit(outShapeForDim(x, redDim), outType, mr);
}

inline Value makeComplexOutScalar(keel::c64 v, ValueType outType, keel::Allocator *mr)
{
    if (outType == ValueType::COMPLEX_SINGLE)
        return Value::complexSingleScalar(keel::as<keel::f32>(v.real()),
                                            keel::as<keel::f32>(v.imag()), mr);
    return Value::complexScalar(v, mr);
}

template <typename OutC, typename AccumOp, typename Finalize>
void complexReduceAlongDimT(const Value &x, keel::i32 redDim, OutC *dst,
                            keel::c64 init, AccumOp accumOp, Finalize finalize)
{
    const auto ext = bnoExtentForDim(x.dims(), redDim);
    auto toOutC = [](keel::c64 v) noexcept -> OutC {
        if constexpr (keel::IsSame<OutC, keel::c32>)
            return keel::c32(keel::as<keel::f32>(v.real()), keel::as<keel::f32>(v.imag()));
        else
            return v;
    };
    if (x.type() == ValueType::COMPLEX_SINGLE) {
        keel::vmath::reduce_bno_op<keel::c32, OutC>(
            x.complexSingleData(), ext.B, ext.N, ext.O, dst, keel::usize{32768u},
            [init]() noexcept { return init; },
            [accumOp](keel::c64 acc, keel::c32 v) noexcept {
                return accumOp(acc, keel::c64(keel::as<keel::f64>(v.real()),
                                              keel::as<keel::f64>(v.imag())));
            },
            [sliceLen = ext.N, finalize, toOutC](keel::c64 acc) noexcept {
                return toOutC(finalize(acc, sliceLen));
            },
            reductionWorkers());
        return;
    }
    keel::ArenaTemp scratch = keel::get_scratch();
    const keel::ArrayRef<keel::c64> cxv = x.viewComplex(scratch);
    keel::vmath::reduce_bno_op<keel::c64, OutC>(
        cxv.data(), ext.B, ext.N, ext.O, dst, keel::usize{32768u},
        [init]() noexcept { return init; },
        accumOp,
        [sliceLen = ext.N, finalize, toOutC](keel::c64 acc) noexcept {
            return toOutC(finalize(acc, sliceLen));
        },
        reductionWorkers());
}

template <typename AccumOp, typename Finalize>
Value reduceComplexAll(const Value &x, ValueType outType, keel::Allocator *mr,
                       keel::c64 init, AccumOp accumOp, Finalize finalize)
{
    if (x.isEmpty() && x.dims().ndim() < 4)
        return Value::matrix(0u, 0u, outType, mr);
    if (x.isScalar() || x.dims().isVector()) {
        keel::ArenaTemp scratch = keel::get_scratch(mr);
        const keel::ArrayRef<keel::c64> cxv = x.viewComplex(scratch);
        keel::c64 acc = init;
        for (keel::usize i = 0u; i < cxv.size(); ++i)
            acc = accumOp(acc, cxv[i]);
        return makeComplexOutScalar(finalize(acc, cxv.size()), outType, mr);
    }
    const keel::i32 redDim = firstNonSingletonDim(x);
    Value out = allocComplexReduceOutput(x, redDim, outType, mr);
    if (outType == ValueType::COMPLEX_SINGLE)
        complexReduceAlongDimT(x, redDim, out.complexSingleDataMut(), init, accumOp, finalize);
    else
        complexReduceAlongDimT(x, redDim, out.complexDataMut(), init, accumOp, finalize);
    return out;
}

template <typename AccumOp, typename Finalize>
Value reduceComplexAlongDim(const Value &x, keel::i32 dim, ValueType outType, keel::Allocator *mr,
                            keel::c64 init, AccumOp accumOp, Finalize finalize)
{
    if (x.isEmpty() && x.dims().ndim() < 4)
        return Value::matrix(0u, 0u, outType, mr);
    if (x.isScalar() || x.dims().isVector()) {
        if (dim != firstNonSingletonDim(x)) {
            const keel::usize n = x.numel();
            if (!x.dims().isVector())
                return makeComplexOutScalar(x.toComplexScalar(), outType, mr);
            Value out = createMatrix({x.dims().rows(), x.dims().cols(), 0u}, outType, mr);
            keel::ArenaTemp scratch = keel::get_scratch(mr);
            const keel::ArrayRef<keel::c64> cxv = x.viewComplex(scratch);
            if (outType == ValueType::COMPLEX_SINGLE) {
                keel::c32 *dst = out.complexSingleDataMut();
                for (keel::usize i = 0u; i < n; ++i)
                    dst[i] = keel::c32(keel::as<keel::f32>(cxv[i].real()),
                                       keel::as<keel::f32>(cxv[i].imag()));
            } else {
                keel::c64 *dst = out.complexDataMut();
                for (keel::usize i = 0u; i < n; ++i) dst[i] = cxv[i];
            }
            return out;
        }
        return reduceComplexAll(x, outType, mr, init, accumOp, finalize);
    }
    Value out = allocComplexReduceOutput(x, dim, outType, mr);
    if (outType == ValueType::COMPLEX_SINGLE)
        complexReduceAlongDimT(x, dim, out.complexSingleDataMut(), init, accumOp, finalize);
    else
        complexReduceAlongDimT(x, dim, out.complexDataMut(), init, accumOp, finalize);
    return out;
}

template <typename Op>
Value runComplexReduction(const Value &x, keel::i32 dim, ValueType outType,
                          keel::Allocator *mr, bool isAll = false)
{
    Value r = Value();
    if (isAll) {
        keel::ArenaTemp scratch = keel::get_scratch(mr);
        const keel::ArrayRef<keel::c64> cxv = x.viewComplex(scratch);
        keel::c64 acc = Op::cInit();
        for (keel::usize i = 0u; i < cxv.size(); ++i) acc = Op::cAccum(acc, cxv[i]);
        r = makeComplexOutScalar(Op::cFinalize(acc, cxv.size()), outType, mr);
    } else if (dim > 0) {
        r = reduceComplexAlongDim(x, dim, outType, mr, Op::cInit(), Op::cAccum, Op::cFinalize);
    } else {
        r = reduceComplexAll(x, outType, mr, Op::cInit(), Op::cAccum, Op::cFinalize);
    }
    return narrowComplex(keel::move(r), mr);
}

template <typename Op>
Value runNativeReduction(const Value &x, keel::i32 dim, ValueType outType, keel::Allocator *mr,
                         bool isAll = false)
{
    auto run = [&](auto tag) {
        using T = decltype(tag);
        if (isAll)
            return reduceAllElementsScalar<T>(x, outType, mr,
                                              Op::init, Op::accum, Op::template finalize<T>);
        return (dim > 0)
            ? reduceTypedAlongDim<T>(x, dim, outType, mr,
                                     Op::init, Op::accum, Op::template finalize<T>)
            : reduceTypedAll<T>(x, outType, mr,
                                Op::init, Op::accum, Op::template finalize<T>);
    };
    switch (outType) {
    case ValueType::DOUBLE: return run(keel::f64{});
    case ValueType::SINGLE: return run(keel::f32{});
    case ValueType::INT8:   return run(keel::i8{});
    case ValueType::INT16:  return run(keel::i16{});
    case ValueType::INT32:  return run(keel::i32{});
    case ValueType::INT64:  return run(keel::i64{});
    case ValueType::UINT8:  return run(keel::u8{});
    case ValueType::UINT16: return run(keel::u16{});
    case ValueType::UINT32: return run(keel::u32{});
    case ValueType::UINT64: return run(keel::u64{});
    default:
        throw Error("internal: unsupported native output type",
                    0, 0, "", "", "numkit:nativeReduce:type");
    }
}

} // namespace numkit::sys::reduce_detail

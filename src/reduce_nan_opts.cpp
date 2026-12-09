// src/reduce_nan_opts.cpp
//
// Option-aware, vecdim, native-output, and omitnan reductions for sum, prod, mean.

#include <keel/arena.h>
#include <keel/complex.h>
#include <keel/core.h>
#include <keel/format.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/small_array.h>
#include <keel/string.h>

#include <numkit/sys/datafun.hpp>
#include <numkit/sys/reductions.hpp>
#include <numkit/value/argcheck.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/value_factory.hpp>
#include <numkit/value/vecdim.hpp>

#include "reduce_detail.hpp"

namespace numkit::sys {
namespace {

using reduce_detail::MeanOp;
using reduce_detail::OutTypeMode;
using reduce_detail::allocComplexReduceOutput;
using reduce_detail::allocReduceOutput;
using reduce_detail::makeComplexOutScalar;
using reduce_detail::makeNativeScalar;
using reduce_detail::parseOutTypeMode;
using reduce_detail::resolveNativeOutType;
using reduce_detail::runComplexReduction;
using reduce_detail::runNativeReduction;
using reduce_detail::toOutT;

inline keel::String lowercaseStr(const Value &v)
{
    keel::String s = v.toString();
    s.to_ascii_lower_in_place();
    return s;
}

enum class StringFlag { Unknown, All, OutType, NanFlag };

inline StringFlag classifyStringFlag(const Value &v)
{
    if (v.type() != ValueType::CHAR) return StringFlag::Unknown;
    const keel::String s = lowercaseStr(v);
    if (s == "all") return StringFlag::All;
    if (s == "default" || s == "double" || s == "native") return StringFlag::OutType;
    if (s == "omitnan" || s == "includenan") return StringFlag::NanFlag;
    return StringFlag::Unknown;
}

template <typename Op>
inline void nanAccumDouble(keel::f64 &acc, keel::usize &count, keel::f64 v)
{
    if (keel::is_nan(v)) return;
    acc = Op::accum(acc, v);
    ++count;
}

template <typename T, typename Op>
inline T nanFinalize(keel::f64 acc, keel::usize nonNanCount)
{
    if constexpr (keel::IsSame<Op, MeanOp>)
        return toOutT<T>(nonNanCount == 0u ? keel::kNaN
                                           : acc / keel::as<keel::f64>(nonNanCount));
    else
        return toOutT<T>(acc);
}

template <typename T, typename Op>
void nanReduceAlongDim(const Value &x, keel::i32 redDim, T *dst)
{
    keel::ArenaTemp scratch = keel::get_scratch();
    const keel::ArrayRef<keel::f64> xv = x.viewDouble(scratch);
    const auto ext = bnoExtentForDim(x.dims(), redDim);
    auto reduceSlice = [&](keel::usize baseOff, keel::usize stride) -> T {
        keel::f64 acc = Op::init;
        keel::usize count = 0u;
        for (keel::usize k = 0u; k < ext.N; ++k)
            nanAccumDouble<Op>(acc, count, xv[baseOff + k * stride]);
        return nanFinalize<T, Op>(acc, count);
    };
    if (ext.B == 1u) {
        for (keel::usize o = 0u; o < ext.O; ++o) dst[o] = reduceSlice(o * ext.N, 1u);
        return;
    }
    for (keel::usize o = 0u; o < ext.O; ++o)
        for (keel::usize b = 0u; b < ext.B; ++b)
            dst[o * ext.B + b] = reduceSlice(o * ext.N * ext.B + b, ext.B);
}

template <typename T, typename Op>
Value nanReduceAll(const Value &x, ValueType outType, keel::Allocator *mr)
{
    if (x.isEmpty() && x.dims().ndim() < 4)
        return Value::matrix(0u, 0u, outType, mr);
    if (x.isScalar() || x.dims().isVector()) {
        keel::ArenaTemp scratch = keel::get_scratch(mr);
        const keel::ArrayRef<keel::f64> xv = x.viewDouble(scratch);
        keel::f64 acc = Op::init;
        keel::usize count = 0u;
        for (keel::usize i = 0u; i < xv.size(); ++i)
            nanAccumDouble<Op>(acc, count, xv[i]);
        return makeNativeScalar<T>(nanFinalize<T, Op>(acc, count), outType, mr);
    }
    const keel::i32 redDim = firstNonSingletonDim(x);
    Value out = allocReduceOutput(x, redDim, outType, mr);
    nanReduceAlongDim<T, Op>(x, redDim, out.dataMut<T>());
    return out;
}

template <typename T, typename Op>
Value nanReduceAlongDimImpl(const Value &x, keel::i32 dim, ValueType outType, keel::Allocator *mr)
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
            for (keel::usize i = 0u; i < n; ++i) dst[i] = toOutT<T>(xv[i]);
            return out;
        }
        return nanReduceAll<T, Op>(x, outType, mr);
    }
    Value out = allocReduceOutput(x, dim, outType, mr);
    nanReduceAlongDim<T, Op>(x, dim, out.dataMut<T>());
    return out;
}

template <typename T, typename Op>
Value nanReduceAllElementsScalar(const Value &x, ValueType outType, keel::Allocator *mr)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    const keel::ArrayRef<keel::f64> xv = x.viewDouble(scratch);
    keel::f64 acc = Op::init;
    keel::usize count = 0u;
    for (keel::usize i = 0u; i < xv.size(); ++i)
        nanAccumDouble<Op>(acc, count, xv[i]);
    return makeNativeScalar<T>(nanFinalize<T, Op>(acc, count), outType, mr);
}

template <typename Op>
Value runNanReduction(const Value &x, keel::i32 dim, ValueType outType, keel::Allocator *mr,
                      bool isAll = false)
{
    auto run = [&](auto tag) {
        using T = decltype(tag);
        if (isAll)
            return nanReduceAllElementsScalar<T, Op>(x, outType, mr);
        return (dim > 0)
            ? nanReduceAlongDimImpl<T, Op>(x, dim, outType, mr)
            : nanReduceAll<T, Op>(x, outType, mr);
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
        throw Error("internal: unsupported nan-aware output type",
                    0, 0, "", "", "numkit:nanReduce:type");
    }
}

inline bool isComplexNaN(keel::c64 c)
{
    return keel::is_nan(c.real()) || keel::is_nan(c.imag());
}

template <typename Op>
Value runComplexNanReduction(const Value &x, keel::i32 dim, ValueType outType, keel::Allocator *mr,
                             bool isAll = false)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    const keel::ArrayRef<keel::c64> cxv = x.viewComplex(scratch);

    auto finalizeOne = [](keel::c64 acc, keel::usize count) -> keel::c64 {
        if constexpr (keel::IsSame<Op, MeanOp>)
            return count == 0u ? keel::c64(keel::kNaN, 0.0)
                               : acc / keel::as<keel::f64>(count);
        else {
            (void)count;
            return acc;
        }
    };
    auto reduceRange = [&](keel::usize baseOff, keel::usize stride, keel::usize n) -> keel::c64 {
        keel::c64 acc = Op::cInit();
        keel::usize count = 0u;
        for (keel::usize k = 0u; k < n; ++k) {
            const keel::c64 v = cxv[baseOff + k * stride];
            if (isComplexNaN(v)) continue;
            acc = Op::cAccum(acc, v);
            ++count;
        }
        return finalizeOne(acc, count);
    };

    if (isAll || x.isScalar() || x.dims().isVector())
        return makeComplexOutScalar(reduceRange(0u, 1u, x.numel()), outType, mr);

    const keel::i32 d = (dim > 0) ? dim : firstNonSingletonDim(x);
    Value out = allocComplexReduceOutput(x, d, outType, mr);
    const auto ext = bnoExtentForDim(x.dims(), d);
    auto writeOut = [&](keel::usize idx, keel::c64 v) {
        if (outType == ValueType::COMPLEX_SINGLE)
            out.complexSingleDataMut()[idx] = keel::c32(keel::as<keel::f32>(v.real()),
                                                        keel::as<keel::f32>(v.imag()));
        else
            out.complexDataMut()[idx] = v;
    };
    if (ext.B == 1u) {
        for (keel::usize o = 0u; o < ext.O; ++o)
            writeOut(o, reduceRange(o * ext.N, 1u, ext.N));
    } else {
        for (keel::usize o = 0u; o < ext.O; ++o)
            for (keel::usize b = 0u; b < ext.B; ++b)
                writeOut(o * ext.B + b, reduceRange(o * ext.N * ext.B + b, ext.B, ext.N));
    }
    return narrowComplex(keel::move(out), mr);
}

struct ReductionFlags {
    keel::i32    dim     = 0;
    bool         isAll   = false;
    OutTypeMode  outMode = OutTypeMode::Default;
    bool         omitNan = false;
    keel::SmallArray<keel::i32, 8> dimSet;
};

ReductionFlags parseReductionFlags(const Value &x, keel::ArrayRef<Value> opts, const char *fn)
{
    ReductionFlags r;
    bool haveDim = false;
    bool haveOutType = false;
    bool haveNanFlag = false;
    for (keel::usize i = 0u; i < opts.size(); ++i) {
        const Value &a = opts[i];
        if (a.isEmpty()) continue;
        if (a.type() == ValueType::CHAR) {
            switch (classifyStringFlag(a)) {
            case StringFlag::All:
                if (haveDim)
                    throw Error(keel::format("{}: dim specified twice", fn),
                                0, 0, fn, "", keel::format_small<96>("numkit:{}:dupDim", fn));
                r.isAll = true; haveDim = true; break;
            case StringFlag::OutType:
                if (haveOutType)
                    throw Error(keel::format("{}: output type specified twice", fn),
                                0, 0, fn, "", keel::format_small<96>("numkit:{}:outtypeDup", fn));
                r.outMode = parseOutTypeMode(a, fn); haveOutType = true; break;
            case StringFlag::NanFlag:
                if (haveNanFlag)
                    throw Error(keel::format("{}: nan flag specified twice", fn),
                                0, 0, fn, "", keel::format_small<96>("numkit:{}:nanFlagDup", fn));
                r.omitNan = (lowercaseStr(a) == "omitnan");
                haveNanFlag = true; break;
            default:
                throw Error(keel::format("{}: unknown flag '{}'", fn, lowercaseStr(a)),
                            0, 0, fn, "", keel::format_small<96>("numkit:{}:badFlag", fn));
            }
        } else {
            if (haveDim)
                throw Error(keel::format("{}: dim specified twice", fn),
                            0, 0, fn, "", keel::format_small<96>("numkit:{}:dupDim", fn));
            if (a.numel() == 1u) {
                r.dim = argcheck::dimArg(a, fn);
            } else {
                r.dimSet = vecdim::parseDimSet(a, fn);
                if (vecdim::coversAllDims(r.dimSet, x)) {
                    r.isAll = true;
                    r.dimSet.clear();
                }
            }
            haveDim = true;
        }
    }
    return r;
}

template <typename Op, typename DefaultFn>
Value dispatchReductionOpts(const Value &first, keel::ArrayRef<Value> opts, const char *fn,
                            keel::Allocator *mr, DefaultFn defaultFn)
{
    const ReductionFlags f = parseReductionFlags(first, opts, fn);
    const ValueType inT = first.type();

    auto run = [&](const Value &x, keel::i32 dim, bool isAll) -> Value {
        if (inT == ValueType::COMPLEX || inT == ValueType::COMPLEX_SINGLE) {
            const ValueType cxOutType =
                (inT == ValueType::COMPLEX_SINGLE && f.outMode != OutTypeMode::Double)
                    ? ValueType::COMPLEX_SINGLE
                    : ValueType::COMPLEX;
            return f.omitNan ? runComplexNanReduction<Op>(x, dim, cxOutType, mr, isAll)
                             : runComplexReduction<Op>(x, dim, cxOutType, mr, isAll);
        }
        auto resolveOut = [&]() -> ValueType {
            if (f.outMode == OutTypeMode::Native) return resolveNativeOutType(inT, fn);
            if (f.outMode == OutTypeMode::Default && inT == ValueType::SINGLE) return ValueType::SINGLE;
            return ValueType::DOUBLE;
        };
        if (f.omitNan)
            return runNanReduction<Op>(x, dim, resolveOut(), mr, isAll);
        if (f.outMode == OutTypeMode::Native)
            return runNativeReduction<Op>(x, dim, resolveNativeOutType(inT, fn), mr, isAll);
        if (f.outMode == OutTypeMode::Default && inT == ValueType::SINGLE)
            return runNativeReduction<Op>(x, dim, ValueType::SINGLE, mr, isAll);
        if (isAll)
            return runNativeReduction<Op>(x, 0, ValueType::DOUBLE, mr, true);
        return defaultFn(x, dim);
    };

    if (!f.dimSet.empty()) {
        Value c = vecdim::collapseDims(first, f.dimSet, mr);
        return vecdim::expandReduced(
            run(c, keel::as<keel::i32>(c.dims().ndim()), false),
            first, f.dimSet, mr);
    }
    return run(first, f.dim, f.isAll);
}

} // namespace

Value sum(const Value &x, keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    return dispatchReductionOpts<reduce_detail::SumOp>(x, opts, "sum", mr,
        [mr](const Value &v, keel::i32 dim) { return (dim > 0) ? sum(v, dim, mr) : sum(v, mr); });
}

Value prod(const Value &x, keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    return dispatchReductionOpts<reduce_detail::ProdOp>(x, opts, "prod", mr,
        [mr](const Value &v, keel::i32 dim) { return (dim > 0) ? prod(v, dim, mr) : prod(v, mr); });
}

Value mean(const Value &x, keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    return dispatchReductionOpts<MeanOp>(x, opts, "mean", mr,
        [mr](const Value &v, keel::i32 dim) { return (dim > 0) ? mean(v, dim, mr) : mean(v, mr); });
}

} // namespace numkit::sys

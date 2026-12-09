// src/reduce_minmax_unary.cpp
//
// Core unary min/max reductions over dim and omitnan, delegating to keel::vmath.

#include <keel/algo.h>
#include <keel/arena.h>
#include <keel/complex.h>
#include <keel/core.h>
#include <keel/format.h>
#include <keel/memory.h>
#include <keel/small_array.h>
#include <keel/string.h>
#include <keel/tuple.h>
#include <keel/vmath.h>

#include <numkit/sys/coercions.hpp>
#include <numkit/sys/datafun.hpp>
#include <numkit/sys/reductions.hpp>
#include <numkit/value/argcheck.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/value_factory.hpp>
#include <numkit/value/vecdim.hpp>

namespace numkit::sys {
namespace {

using CharStorage = keel::Conditional<keel::IsSigned<char>, keel::i8, keel::u8>;

inline keel::u32 minMaxWorkers() noexcept
{
#if defined(NUMKIT_WITH_THREADS)
    return 6u;
#else
    return 1u;
#endif
}

template <typename T>
inline Value makeScalarT(T v, ValueType outType, keel::Allocator *mr)
{
    if (outType == ValueType::DOUBLE)
        return Value::scalar(keel::as<keel::f64>(v), mr);
    if (outType == ValueType::LOGICAL)
        return Value::logicalScalar(v != 0, mr);
    auto r = Value::matrix(1u, 1u, outType, mr);
    r.dataMut<T>()[0] = v;
    return r;
}

inline keel::Pair<Value, Value>
allocMinMaxOutputs(const Value &x, keel::i32 redDim, ValueType outType, keel::Allocator *mr)
{
    const bool nonEmptySlice = (x.dims().dim(redDim - 1) > 0u);
    if (x.dims().ndim() >= 4 && redDim >= 1) {
        keel::ArenaTemp scratch = keel::get_scratch(mr);
        auto shape = outShapeForDimND(x, redDim, scratch.allocator());
        const keel::i32 nd = keel::as<keel::i32>(shape.size());
        if (nonEmptySlice) {
            return {Value::matrixNDUninit(shape.data(), nd, outType, mr),
                    Value::matrixNDUninit(shape.data(), nd, ValueType::DOUBLE, mr)};
        }
        return {Value::matrixND(shape.data(), nd, outType, mr),
                Value::matrixND(shape.data(), nd, ValueType::DOUBLE, mr)};
    }
    auto outShape = outShapeForDim(x, redDim);
    if (nonEmptySlice) {
        return {createMatrixUninit(outShape, outType, mr),
                createMatrixUninit(outShape, ValueType::DOUBLE, mr)};
    }
    return {createMatrix(outShape, outType, mr),
            createMatrix(outShape, ValueType::DOUBLE, mr)};
}

inline keel::Tuple<Value, Value>
emptyMinMaxResult(const Value &x, keel::i32 dimArg, ValueType outType, keel::Allocator *mr)
{
    if (outType == ValueType::EMPTY)
        outType = ValueType::DOUBLE;
    const auto &d = x.dims();
    keel::i32 opDim = dimArg;
    if (opDim < 1) {
        opDim = 1;
        const keel::i32 nd = d.ndim();
        for (keel::i32 i = 0; i < nd; ++i)
            if (d.dim(i) != 1u) { opDim = i + 1; break; }
    }
    auto clamp1 = [](keel::usize s) -> keel::usize { return s < 1u ? s : 1u; };
    DimsArg o{d.rows(), d.cols(), d.is3D() ? d.pages() : 0u};
    switch (opDim) {
        case 1: o.rows  = clamp1(o.rows); break;
        case 2: o.cols  = clamp1(o.cols); break;
        case 3: o.pages = (o.pages == 0u) ? 0u : 1u; break;
        default: break;
    }
    return {createMatrix(o, outType, mr),
            createMatrix(o, ValueType::DOUBLE, mr)};
}

template <typename T>
inline const T *readTypedPtr(const Value &x)
{
    if constexpr (keel::IsSame<T, keel::u8>) {
        if (x.isLogical()) return x.logicalData();
    }
    if constexpr (keel::IsSame<T, CharStorage>) {
        if (x.isChar()) return reinterpret_cast<const T *>(x.charData());
    }
    return x.data<T>();
}

template <typename T>
inline T *writeTypedPtr(Value &out)
{
    if constexpr (keel::IsSame<T, keel::u8>) {
        if (out.isLogical()) return out.logicalDataMut();
    }
    if constexpr (keel::IsSame<T, CharStorage>) {
        if (out.isChar()) return reinterpret_cast<T *>(out.charDataMut());
    }
    return out.dataMut<T>();
}

template <typename T>
keel::Tuple<Value, Value>
reduceMinMaxScalarOrVecT(const Value &x, bool isMax, bool omitNan, ValueType outType, keel::Allocator *mr)
{
    const T *ptr = readTypedPtr<T>(x);
    T best{};
    keel::f64 idx1 = 1.0;
    keel::vmath::reduce_minmax_1d<T>(ptr, x.numel(), isMax, omitNan, best, idx1, minMaxWorkers());
    return keel::make_tuple(makeScalarT<T>(best, outType, mr), Value::scalar(idx1, mr));
}

template <typename T>
keel::Tuple<Value, Value>
reduceMinMaxAlongDimT(const Value &x, keel::i32 dim, bool isMax, bool omitNan,
                      ValueType outType, keel::Allocator *mr)
{
    if (x.isScalar() || x.dims().isVector()) {
        if (dim <= 0 || dim == firstNonSingletonDim(x))
            return reduceMinMaxScalarOrVecT<T>(x, isMax, omitNan, outType, mr);
        const keel::usize n = x.numel();
        const T *src = readTypedPtr<T>(x);
        if (!x.dims().isVector()) {
            return keel::make_tuple(makeScalarT<T>(src[0], outType, mr),
                                    Value::scalar(1.0, mr));
        }
        Value out    = createMatrixUninit({x.dims().rows(), x.dims().cols(), 0u}, outType, mr);
        Value outIdx = createMatrixUninit({x.dims().rows(), x.dims().cols(), 0u}, ValueType::DOUBLE, mr);
        keel::copy_n(src, n, writeTypedPtr<T>(out));
        keel::fill_n(outIdx.doubleDataMut(), n, 1.0);
        return keel::make_tuple(keel::move(out), keel::move(outIdx));
    }
    const keel::i32 redDim = (dim <= 0) ? firstNonSingletonDim(x) : dim;
    auto [out, outIdx] = allocMinMaxOutputs(x, redDim, outType, mr);
    const auto ext = bnoExtentForDim(x.dims(), redDim);
    keel::vmath::reduce_minmax_bno<T>(
        readTypedPtr<T>(x), ext.B, ext.N, ext.O, isMax, omitNan,
        writeTypedPtr<T>(out), outIdx.doubleDataMut(), minMaxWorkers());
    return keel::make_tuple(keel::move(out), keel::move(outIdx));
}

template <typename C>
inline Value makeComplexScalarT(C v, keel::Allocator *mr)
{
    if constexpr (keel::IsSame<C, keel::c32>)
        return Value::complexSingleScalar(v, mr);
    else
        return Value::complexScalar(v, mr);
}

template <typename C, ValueType VT>
keel::Tuple<Value, Value>
reduceMinMaxComplexT(const Value &x, keel::i32 dim, bool isMax, bool omitNan, keel::Allocator *mr)
{
    const C *src = x.data<C>();
    if (x.isScalar() || x.dims().isVector()) {
        if (dim > 0 && dim != firstNonSingletonDim(x)) {
            const keel::usize n = x.numel();
            if (!x.dims().isVector())
                return keel::make_tuple(makeComplexScalarT(src[0], mr), Value::scalar(1.0, mr));
            Value out    = createMatrixUninit({x.dims().rows(), x.dims().cols(), 0u}, VT, mr);
            Value outIdx = createMatrixUninit({x.dims().rows(), x.dims().cols(), 0u}, ValueType::DOUBLE, mr);
            keel::copy_n(src, n, out.dataMut<C>());
            keel::fill_n(outIdx.doubleDataMut(), n, 1.0);
            return keel::make_tuple(keel::move(out), keel::move(outIdx));
        }
        C best{};
        keel::f64 idx1 = 1.0;
        keel::vmath::reduce_minmax_complex_1d(src, x.numel(), isMax, omitNan, best, idx1);
        return keel::make_tuple(makeComplexScalarT(best, mr), Value::scalar(idx1, mr));
    }
    const keel::i32 redDim = (dim <= 0) ? firstNonSingletonDim(x) : dim;
    auto [out, outIdx] = allocMinMaxOutputs(x, redDim, VT, mr);
    const auto ext = bnoExtentForDim(x.dims(), redDim);
    keel::vmath::reduce_minmax_complex_bno(
        src, ext.B, ext.N, ext.O, isMax, omitNan,
        out.dataMut<C>(), outIdx.doubleDataMut());
    return keel::make_tuple(keel::move(out), keel::move(outIdx));
}

keel::Tuple<Value, Value>
dispatchMinMax(const Value &x, keel::i32 dim, bool isMax, bool omitNan,
               keel::Allocator *mr, const char *fn)
{
    if (x.numel() == 0u)
        return emptyMinMaxResult(x, (dim > 0) ? dim : -1, x.type(), mr);

    const keel::i32 resolvedDim = (dim > 0) ? resolveDim(x, dim, fn) : 0;
    const ValueType vt = x.type();
    if (vt == ValueType::COMPLEX_SINGLE)
        return reduceMinMaxComplexT<keel::c32, ValueType::COMPLEX_SINGLE>(x, resolvedDim, isMax, omitNan, mr);
    if (vt == ValueType::COMPLEX)
        return reduceMinMaxComplexT<keel::c64, ValueType::COMPLEX>(x, resolvedDim, isMax, omitNan, mr);
    if (omitNan) {
        if (vt == ValueType::DOUBLE)
            return reduceMinMaxAlongDimT<keel::f64>(x, resolvedDim, isMax, true, ValueType::DOUBLE, mr);
        if (vt == ValueType::SINGLE)
            return reduceMinMaxAlongDimT<keel::f32>(x, resolvedDim, isMax, true, ValueType::SINGLE, mr);
    }

    switch (vt) {
    case ValueType::DOUBLE:  return reduceMinMaxAlongDimT<keel::f64>(x, resolvedDim, isMax, false, ValueType::DOUBLE, mr);
    case ValueType::SINGLE:  return reduceMinMaxAlongDimT<keel::f32>(x, resolvedDim, isMax, false, ValueType::SINGLE, mr);
    case ValueType::INT8:    return reduceMinMaxAlongDimT<keel::i8 >(x, resolvedDim, isMax, false, ValueType::INT8, mr);
    case ValueType::INT16:   return reduceMinMaxAlongDimT<keel::i16>(x, resolvedDim, isMax, false, ValueType::INT16, mr);
    case ValueType::INT32:   return reduceMinMaxAlongDimT<keel::i32>(x, resolvedDim, isMax, false, ValueType::INT32, mr);
    case ValueType::INT64:   return reduceMinMaxAlongDimT<keel::i64>(x, resolvedDim, isMax, false, ValueType::INT64, mr);
    case ValueType::UINT8:   return reduceMinMaxAlongDimT<keel::u8 >(x, resolvedDim, isMax, false, ValueType::UINT8, mr);
    case ValueType::UINT16:  return reduceMinMaxAlongDimT<keel::u16>(x, resolvedDim, isMax, false, ValueType::UINT16, mr);
    case ValueType::UINT32:  return reduceMinMaxAlongDimT<keel::u32>(x, resolvedDim, isMax, false, ValueType::UINT32, mr);
    case ValueType::UINT64:  return reduceMinMaxAlongDimT<keel::u64>(x, resolvedDim, isMax, false, ValueType::UINT64, mr);
    case ValueType::LOGICAL: return reduceMinMaxAlongDimT<keel::u8 >(x, resolvedDim, isMax, false, ValueType::LOGICAL, mr);
    case ValueType::CHAR:    return reduceMinMaxAlongDimT<CharStorage>(x, resolvedDim, isMax, false, ValueType::CHAR, mr);
    default:
        throw Error(keel::format("{}: unsupported input type", fn),
                    0, 0, fn, "", keel::format("numkit:{}:type", fn));
    }
}

} // namespace

keel::Tuple<Value, Value> max(const Value &x, keel::Allocator *mr)
{
    return dispatchMinMax(x, 0, true, false, mr, "max");
}

keel::Tuple<Value, Value> min(const Value &x, keel::Allocator *mr)
{
    return dispatchMinMax(x, 0, false, false, mr, "min");
}

keel::Tuple<Value, Value> max(const Value &x, keel::i32 dim, keel::Allocator *mr)
{
    return dispatchMinMax(x, dim, true, false, mr, "max");
}

keel::Tuple<Value, Value> min(const Value &x, keel::i32 dim, keel::Allocator *mr)
{
    return dispatchMinMax(x, dim, false, false, mr, "min");
}

keel::Tuple<Value, Value> maxOmitNan(const Value &x, keel::i32 dim, keel::Allocator *mr)
{
    return dispatchMinMax(x, dim, true, true, mr, "max");
}

keel::Tuple<Value, Value> minOmitNan(const Value &x, keel::i32 dim, keel::Allocator *mr)
{
    return dispatchMinMax(x, dim, false, true, mr, "min");
}

keel::Tuple<Value, Value> bounds(const Value &x, keel::Allocator *mr)
{
    return bounds(x, 0, mr);
}

keel::Tuple<Value, Value> bounds(const Value &x, keel::i32 dim, keel::Allocator *mr)
{
    const Value a0 = x.isChar() ? toDoubleArray(x, mr) : x;
    auto [s, _i0] = minOmitNan(a0, dim, mr);
    auto [l, _i1] = maxOmitNan(a0, dim, mr);
    return keel::make_tuple(keel::move(s), keel::move(l));
}

void bounds(const Value &x, keel::ArrayRef<Value> opts, keel::MutArrayRef<Value> outs, keel::Allocator *mr)
{
    if (opts.size() > 2u)
        argcheck::checkNargin(1u + opts.size(), 1u, 3u, "bounds");

    bool omitNan = true;
    bool isAll = false;
    keel::i32 dim = 0;
    keel::SmallArray<keel::i32, 8> vecdimSet;
    for (keel::usize i = 0u; i < opts.size(); ++i) {
        const Value &o = opts[i];
        if (o.isEmpty()) continue;
        if (o.isText()) {
            keel::String s = o.toString();
            s.to_ascii_lower_in_place();
            if (s == "all") isAll = true;
            else if (s == "omitnan") omitNan = true;
            else if (s == "includenan") omitNan = false;
            else throw Error(keel::format("bounds: unknown flag '{}'", s),
                             0, 0, "bounds", "", "numkit:bounds:badFlag");
        } else if (o.numel() > 1u) {
            vecdimSet = vecdim::parseDimSet(o, "bounds");
        } else {
            dim = argcheck::dimArg(o, "bounds");
        }
    }

    const Value a0 = x.isChar() ? toDoubleArray(x, mr) : x;
    if (isAll) {
        Value flat = a0.reshapeDims(Dims(a0.numel(), 1u), mr);
        auto [s, _i0] = omitNan ? minOmitNan(flat, 0, mr) : min(flat, 0, mr);
        auto [l, _i1] = omitNan ? maxOmitNan(flat, 0, mr) : max(flat, 0, mr);
        if (!outs.empty()) outs[0] = keel::move(s);
        if (outs.size() > 1u) outs[1] = keel::move(l);
        return;
    }
    if (!vecdimSet.empty()) {
        Value c = vecdim::collapseDims(a0, vecdimSet, mr);
        const keel::i32 cd = keel::as<keel::i32>(c.dims().ndim());
        auto [s, _i0] = omitNan ? minOmitNan(c, cd, mr) : min(c, cd, mr);
        auto [l, _i1] = omitNan ? maxOmitNan(c, cd, mr) : max(c, cd, mr);
        if (!outs.empty()) outs[0] = vecdim::expandReduced(keel::move(s), a0, vecdimSet, mr);
        if (outs.size() > 1u) outs[1] = vecdim::expandReduced(keel::move(l), a0, vecdimSet, mr);
        return;
    }
    auto [s, _i0] = omitNan ? minOmitNan(a0, dim, mr) : min(a0, dim, mr);
    auto [l, _i1] = omitNan ? maxOmitNan(a0, dim, mr) : max(a0, dim, mr);
    if (!outs.empty()) outs[0] = keel::move(s);
    if (outs.size() > 1u) outs[1] = keel::move(l);
}

} // namespace numkit::sys

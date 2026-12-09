// src/reduce_cum.cpp
//
// Cumulative scans (cumsum, cumprod, cummax, cummin) over numkit::Value.

#include <keel/arena.h>
#include <keel/complex.h>
#include <keel/core.h>
#include <keel/format.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/string.h>
#include <keel/tensor_layout.h>
#include <keel/vmath.h>

#include <numkit/sys/coercions.hpp>
#include <numkit/sys/datafun.hpp>
#include <numkit/sys/reductions.hpp>
#include <numkit/value/argcheck.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/value_factory.hpp>

namespace numkit::sys {
namespace {

Value allocSameShapeUninit(const Value &x, ValueType vt, keel::Allocator *mr, const char *fn)
{
    const auto &dd = x.dims();
    const keel::i32 nd = dd.ndim();
    if (nd > Dims::kMaxRank)
        throw Error(keel::format("{}: rank exceeds 32", fn),
                    0, 0, fn, "", keel::format("numkit:{}:tooManyDims", fn));
    keel::usize outDims[Dims::kMaxRank];
    for (keel::i32 i = 0; i < nd; ++i) outDims[i] = dd.dim(i);
    return Value::matrixNDUninit(outDims, nd, vt, mr);
}

Value cumIntegerNative(const Value &x, keel::i32 dim, bool isProd, keel::Allocator *mr)
{
    const keel::i32 d = (dim > 0)
        ? resolveDim(x, dim, isProd ? "cumprod" : "cumsum")
        : firstNonSingletonDim(x);
    Value r = allocSameShapeUninit(x, x.type(), mr, isProd ? "cumprod" : "cumsum");
    if (x.numel() == 0u) return r;
    const auto ext = bnoExtentForDim(x.dims(), d);
    if (ext.B == 0u || ext.N == 0u || ext.O == 0u) return r;

    const keel::vmath::CumScanOp op = isProd ? keel::vmath::CumScanOp::Prod : keel::vmath::CumScanOp::Sum;
    switch (x.type()) {
    case ValueType::INT8:   keel::vmath::cumscan_bno_int_sat<keel::i8> (op, x.int8Data(),   ext.B, ext.N, ext.O, false, r.int8DataMut());   break;
    case ValueType::INT16:  keel::vmath::cumscan_bno_int_sat<keel::i16>(op, x.int16Data(),  ext.B, ext.N, ext.O, false, r.int16DataMut());  break;
    case ValueType::INT32:  keel::vmath::cumscan_bno_int_sat<keel::i32>(op, x.int32Data(),  ext.B, ext.N, ext.O, false, r.int32DataMut());  break;
    case ValueType::INT64:  keel::vmath::cumscan_bno_int_sat<keel::i64>(op, x.int64Data(),  ext.B, ext.N, ext.O, false, r.int64DataMut());  break;
    case ValueType::UINT8:  keel::vmath::cumscan_bno_int_sat<keel::u8> (op, x.uint8Data(),  ext.B, ext.N, ext.O, false, r.uint8DataMut());  break;
    case ValueType::UINT16: keel::vmath::cumscan_bno_int_sat<keel::u16>(op, x.uint16Data(), ext.B, ext.N, ext.O, false, r.uint16DataMut()); break;
    case ValueType::UINT32: keel::vmath::cumscan_bno_int_sat<keel::u32>(op, x.uint32Data(), ext.B, ext.N, ext.O, false, r.uint32DataMut()); break;
    case ValueType::UINT64: keel::vmath::cumscan_bno_int_sat<keel::u64>(op, x.uint64Data(), ext.B, ext.N, ext.O, false, r.uint64DataMut()); break;
    default: break;
    }
    return r;
}

Value cumComplexAlongDim(const Value &x, keel::i32 d, keel::vmath::CumScanOp op,
                         bool omitNan, const char *fn, keel::Allocator *mr)
{
    Value r = allocSameShapeUninit(x, x.type(), mr, fn);
    if (x.numel() == 0u) return r;
    const auto ext = bnoExtentForDim(x.dims(), d);
    if (ext.N == 0u || ext.B == 0u || ext.O == 0u) return r;
    if (x.type() == ValueType::COMPLEX_SINGLE) {
        keel::vmath::cumscan_bno_c32(op, x.complexSingleData(), ext.B, ext.N, ext.O, false, omitNan, r.complexSingleDataMut());
    } else {
        keel::vmath::cumscan_bno_c64(op, x.complexData(), ext.B, ext.N, ext.O, false, omitNan, r.complexDataMut());
    }
    return r;
}

Value cumScanDispatch(const Value &xin, keel::i32 dim, keel::vmath::CumScanOp op,
                      bool omitNan, const char *fn, keel::Allocator *mr)
{
    if (xin.isEmpty())
        return Value::matrix(0u, 0u, ValueType::DOUBLE, mr);
    const Value x = toDoubleArray(xin, mr);
    if (x.isScalar()) {
        auto r = Value::matrixUninit(x.dims().rows(), x.dims().cols(), ValueType::DOUBLE, mr);
        r.doubleDataMut()[0] = x.toScalar();
        return r;
    }
    if (x.dims().isVector()) {
        auto r = Value::matrixUninit(x.dims().rows(), x.dims().cols(), ValueType::DOUBLE, mr);
        keel::vmath::cumscan_bno_f64(op, x.doubleData(), 1u, x.numel(), 1u, false, omitNan, r.doubleDataMut());
        return r;
    }
    const keel::i32 d = resolveDim(x, dim, fn);
    const keel::i32 nd = x.dims().ndim();
    if (nd > Dims::kMaxRank)
        throw Error(keel::format("{}: rank exceeds 32", fn),
                    0, 0, fn, "", keel::format("numkit:{}:tooManyDims", fn));
    if (d > nd) return x;
    Value r = allocSameShapeUninit(x, ValueType::DOUBLE, mr, fn);
    const auto ext = bnoExtentForDim(x.dims(), d);
    keel::vmath::cumscan_bno_f64(op, x.doubleData(), ext.B, ext.N, ext.O, false, omitNan, r.doubleDataMut());
    return r;
}

} // namespace

Value cumsum(const Value &x, keel::Allocator *mr)  { return cumsum(x, 0, mr); }
Value cumprod(const Value &x, keel::Allocator *mr) { return cumprod(x, 0, mr); }
Value cummax(const Value &x, keel::Allocator *mr)  { return cummax(x, 0, mr); }
Value cummin(const Value &x, keel::Allocator *mr)  { return cummin(x, 0, mr); }

Value cumsum(const Value &x, keel::i32 dim, keel::Allocator *mr)
{
    if (isIntegerType(x.type()))
        return cumIntegerNative(x, dim, false, mr);
    if (x.isComplex())
        return cumComplexAlongDim(x, dim <= 0 ? firstNonSingletonDim(x) : dim, keel::vmath::CumScanOp::Sum, false, "cumsum", mr);
    if (x.isLogical())
        return cumsum(toDoubleArray(x, mr), dim, mr);
    return cumScanDispatch(x, dim, keel::vmath::CumScanOp::Sum, false, "cumsum", mr);
}

Value cumprod(const Value &x, keel::i32 dim, keel::Allocator *mr)
{
    if (isIntegerType(x.type()))
        return cumIntegerNative(x, dim, true, mr);
    if (x.isComplex())
        return cumComplexAlongDim(x, dim <= 0 ? firstNonSingletonDim(x) : dim, keel::vmath::CumScanOp::Prod, false, "cumprod", mr);
    if (x.isLogical())
        return cumprod(toDoubleArray(x, mr), dim, mr);
    return cumScanDispatch(x, dim, keel::vmath::CumScanOp::Prod, false, "cumprod", mr);
}

Value cummax(const Value &x, keel::i32 dim, keel::Allocator *mr)
{
    if (x.isLogical() || isIntegerType(x.type()))
        return narrowDoubleToType(cummax(toDoubleArray(x, mr), dim, mr), x.type(), mr);
    if (x.isComplex())
        return cumComplexAlongDim(x, dim <= 0 ? firstNonSingletonDim(x) : dim, keel::vmath::CumScanOp::Max, true, "cummax", mr);
    return cumScanDispatch(x, dim, keel::vmath::CumScanOp::Max, true, "cummax", mr);
}

Value cummin(const Value &x, keel::i32 dim, keel::Allocator *mr)
{
    if (x.isLogical() || isIntegerType(x.type()))
        return narrowDoubleToType(cummin(toDoubleArray(x, mr), dim, mr), x.type(), mr);
    if (x.isComplex())
        return cumComplexAlongDim(x, dim <= 0 ? firstNonSingletonDim(x) : dim, keel::vmath::CumScanOp::Min, true, "cummin", mr);
    return cumScanDispatch(x, dim, keel::vmath::CumScanOp::Min, true, "cummin", mr);
}

} // namespace numkit::sys

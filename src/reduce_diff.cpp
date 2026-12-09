// src/reduce_diff.cpp
//
// Discrete differences (diff) over numkit::Value.

#include <keel/core.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/vmath.h>

#include <numkit/sys/coercions.hpp>
#include <numkit/sys/datafun.hpp>
#include <numkit/sys/reductions.hpp>
#include <numkit/value/argcheck.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>

namespace numkit::sys {
namespace {

Value makeDiffOutput(const Dims &srcDims, keel::i32 d, keel::usize step, ValueType vt,
                     keel::Allocator *mr)
{
    const keel::i32 nd = srcDims.ndim();
    if (nd > Dims::kMaxRank)
        throw Error("diff: rank exceeds 32",
                    0, 0, "diff", "", "numkit:diff:tooManyDims");
    keel::usize outDims[Dims::kMaxRank];
    for (keel::i32 i = 0; i < nd; ++i) outDims[i] = srcDims.dim(i);
    outDims[d - 1] = (outDims[d - 1] >= step) ? (outDims[d - 1] - step) : 0u;
    return Value::matrixND(outDims, nd, vt, mr);
}

Value diffInteger(const Value &x, keel::i32 n, keel::i32 d, keel::Allocator *mr)
{
    const ValueType vt = x.type();
    Value cur = x;
    for (keel::i32 pass = 0; pass < n; ++pass) {
        const auto &curDims = cur.dims();
        Value out = makeDiffOutput(curDims, d, 1u, vt, mr);
        const auto ext = bnoExtentForDim(curDims, d);
        switch (vt) {
        case ValueType::INT8:   keel::vmath::diff_once_bno_int_sat<keel::i8> (cur.int8Data(),   ext.B, ext.N, ext.O, out.int8DataMut());   break;
        case ValueType::INT16:  keel::vmath::diff_once_bno_int_sat<keel::i16>(cur.int16Data(),  ext.B, ext.N, ext.O, out.int16DataMut());  break;
        case ValueType::INT32:  keel::vmath::diff_once_bno_int_sat<keel::i32>(cur.int32Data(),  ext.B, ext.N, ext.O, out.int32DataMut());  break;
        case ValueType::INT64:  keel::vmath::diff_once_bno_int_sat<keel::i64>(cur.int64Data(),  ext.B, ext.N, ext.O, out.int64DataMut());  break;
        case ValueType::UINT8:  keel::vmath::diff_once_bno_int_sat<keel::u8> (cur.uint8Data(),  ext.B, ext.N, ext.O, out.uint8DataMut());  break;
        case ValueType::UINT16: keel::vmath::diff_once_bno_int_sat<keel::u16>(cur.uint16Data(), ext.B, ext.N, ext.O, out.uint16DataMut()); break;
        case ValueType::UINT32: keel::vmath::diff_once_bno_int_sat<keel::u32>(cur.uint32Data(), ext.B, ext.N, ext.O, out.uint32DataMut()); break;
        case ValueType::UINT64: keel::vmath::diff_once_bno_int_sat<keel::u64>(cur.uint64Data(), ext.B, ext.N, ext.O, out.uint64DataMut()); break;
        default: break;
        }
        cur = keel::move(out);
    }
    return cur;
}

} // namespace

Value diff(const Value &x, keel::Allocator *mr)
{
    return diff(x, 1, 0, mr);
}

Value diff(const Value &x, keel::i32 n, keel::i32 dim, keel::Allocator *mr)
{
    if (n < 1)
        throw Error("diff: Difference order N must be a positive integer scalar",
                    0, 0, "diff", "", "numkit:diff:badOrder");

    const bool isInt = isIntegerType(x.type());
    if (x.isScalar())
        return Value::matrix(1u, 0u, isInt ? x.type() : ValueType::DOUBLE, mr);

    const keel::i32 d = resolveDim(x, dim, "diff");
    const auto &dd = x.dims();
    const keel::usize sliceLen = (d >= 1 && d <= dd.ndim()) ? dd.dim(d - 1) : 1u;

    if (sliceLen <= keel::as<keel::usize>(n)) {
        if (isInt) {
            const keel::i32 nd = dd.ndim();
            keel::usize outDims[Dims::kMaxRank];
            for (keel::i32 i = 0; i < nd; ++i) outDims[i] = dd.dim(i);
            outDims[d - 1] = 0u;
            return Value::matrixND(outDims, nd, x.type(), mr);
        }
        return makeDiffOutput(dd, d, sliceLen, ValueType::DOUBLE, mr);
    }

    if (isInt)
        return diffInteger(x, n, d, mr);

    if (x.type() == ValueType::COMPLEX_SINGLE) {
        Value cur = x;
        for (keel::i32 pass = 0; pass < n; ++pass) {
            const auto &curDims = cur.dims();
            auto out = makeDiffOutput(curDims, d, 1u, ValueType::COMPLEX_SINGLE, mr);
            const auto ext = bnoExtentForDim(curDims, d);
            keel::vmath::diff_once_bno_c32(cur.complexSingleData(), ext.B, ext.N, ext.O, out.complexSingleDataMut());
            cur = keel::move(out);
        }
        return cur;
    }
    if (x.type() == ValueType::COMPLEX) {
        Value cur = x;
        for (keel::i32 pass = 0; pass < n; ++pass) {
            const auto &curDims = cur.dims();
            auto out = makeDiffOutput(curDims, d, 1u, ValueType::COMPLEX, mr);
            const auto ext = bnoExtentForDim(curDims, d);
            keel::vmath::diff_once_bno_c64(cur.complexData(), ext.B, ext.N, ext.O, out.complexDataMut());
            cur = keel::move(out);
        }
        return cur;
    }

    Value cur = toDoubleArray(x, mr);
    for (keel::i32 pass = 0; pass < n; ++pass) {
        const auto &curDims = cur.dims();
        auto out = makeDiffOutput(curDims, d, 1u, ValueType::DOUBLE, mr);
        const auto ext = bnoExtentForDim(curDims, d);
        keel::vmath::diff_once_bno_f64(cur.doubleData(), ext.B, ext.N, ext.O, out.doubleDataMut());
        cur = keel::move(out);
    }
    return cur;
}

Value diff(const Value &x, keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    if (opts.size() > 2u)
        argcheck::checkNargin(1u + opts.size(), 1u, 3u, "diff");

    keel::i32 n = 1;
    keel::i32 dim = 0;
    if (!opts.empty() && !opts[0].isEmpty()) {
        if (opts[0].numel() != 1u)
            throw Error("diff: Difference order N must be a positive integer scalar",
                        0, 0, "diff", "", "numkit:diff:badOrder");
        const keel::f64 nv = opts[0].toScalar();
        if (!keel::is_finite(nv) || nv != keel::floor(nv) || nv < 1.0)
            throw Error("diff: Difference order N must be a positive integer scalar",
                        0, 0, "diff", "", "numkit:diff:badOrder");
        n = keel::as<keel::i32>(nv);
    }
    if (opts.size() >= 2u && !opts[1].isEmpty())
        dim = argcheck::dimArg(opts[1], "diff");
    return narrowComplex(diff(x, n, dim, mr), mr);
}

} // namespace numkit::sys

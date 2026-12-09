// src/reduce_logical.cpp
//
// Logical reductions (anyOf, allOf, any, all) delegating B x N x O scans to keel::vmath.

#include <keel/arena.h>
#include <keel/core.h>
#include <keel/format.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/vmath.h>

#include <numkit/sys/datafun.hpp>
#include <numkit/sys/reductions.hpp>
#include <numkit/value/argcheck.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/value_factory.hpp>

namespace numkit::sys {
namespace {

template <bool IsAny>
void runLogicalBno(const Value &x, keel::usize B, keel::usize sliceLen, keel::usize O, keel::u8 *dst)
{
    if (x.type() == ValueType::DOUBLE) {
        keel::vmath::reduce_any_all_bno_f64(x.doubleData(), B, sliceLen, O, IsAny, dst);
        return;
    }
    if (x.type() == ValueType::LOGICAL) {
        keel::vmath::reduce_any_all_bno_u8(x.logicalData(), B, sliceLen, O, IsAny, dst);
        return;
    }
    if (x.type() == ValueType::COMPLEX_SINGLE) {
        keel::vmath::reduce_any_all_bno_c32(x.complexSingleData(), B, sliceLen, O, IsAny, dst);
        return;
    }
    if (x.type() == ValueType::COMPLEX) {
        keel::vmath::reduce_any_all_bno_c64(x.complexData(), B, sliceLen, O, IsAny, dst);
        return;
    }
    keel::ArenaTemp scratch = keel::get_scratch();
    const keel::ArrayRef<keel::f64> xv = x.viewDouble(scratch);
    keel::vmath::reduce_any_all_bno_f64(xv.data(), B, sliceLen, O, IsAny, dst);
}

template <bool IsAny>
Value logicalReduceImpl(const Value &x, keel::i32 dim, keel::Allocator *mr)
{
    if (x.isEmpty())
        return Value::logicalScalar(IsAny ? false : true, mr);
    if (x.isScalar()) {
        const bool nz = x.isComplex()
            ? (x.toComplex().real() != 0.0 || x.toComplex().imag() != 0.0)
            : (x.toScalar() != 0.0);
        return Value::logicalScalar(nz, mr);
    }
    if (x.dims().isVector()) {
        keel::u8 res = 0u;
        runLogicalBno<IsAny>(x, 1u, x.numel(), 1u, &res);
        return Value::logicalScalar(res != 0u, mr);
    }

    const keel::i32 d = resolveDim(x, dim, IsAny ? "any" : "all");
    const auto &dd = x.dims();
    const auto ext = bnoExtentForDim(dd, d);

    if (dd.ndim() >= 4 && d >= 1 && d <= dd.ndim()) {
        keel::ArenaTemp scratch = keel::get_scratch(mr);
        auto shape = outShapeForDimND(x, d, scratch.allocator());
        Value out = Value::matrixNDUninit(
            shape.data(), keel::as<keel::i32>(shape.size()), ValueType::LOGICAL, mr);
        runLogicalBno<IsAny>(x, ext.B, ext.N, ext.O, out.logicalDataMut());
        return out;
    }

    const auto outShape = outShapeForDim(x, d);
    Value out = createMatrixUninit(outShape, ValueType::LOGICAL, mr);
    runLogicalBno<IsAny>(x, ext.B, ext.N, ext.O, out.logicalDataMut());
    return out;
}

template <bool IsAny, bool EmptyAllResult>
Value logicalReduceOpts(const Value &x, keel::ArrayRef<Value> opts,
                        const char *fnName, keel::Allocator *mr)
{
    if (opts.size() > 1u)
        argcheck::checkNargin(1u + opts.size(), 1u, 2u, fnName);

    auto runDim = [&](const Value &in, keel::i32 d) -> Value {
        return IsAny ? anyOf(in, d, mr) : allOf(in, d, mr);
    };

    if (!opts.empty() && !opts[0].isEmpty()) {
        const Value &opt0 = opts[0];
        if (opt0.isText()) {
            const keel::StringRef opt = opt0.asStringRef();
            if (opt.equals_ignore_ascii_case("all")) {
                if (x.numel() == 0u)
                    return Value::logicalScalar(EmptyAllResult, mr);
                Value cur = x;
                const keel::i32 nd = cur.dims().ndim();
                for (keel::i32 d = 1; d <= nd; ++d)
                    cur = runDim(cur, d);
                return cur;
            }
        }
        if (!opt0.isScalar() && opt0.isNumeric()) {
            if (opt0.isComplex())
                throw Error(keel::format("{}: dimension argument must be real", fnName),
                            0, 0, fnName, "", keel::format_small<96>("numkit:{}:dimNotReal", fnName));
            keel::ArenaTemp scratch = keel::get_scratch(mr);
            const keel::ArrayRef<keel::f64> dv = opt0.viewDouble(scratch);
            const keel::usize ndv = dv.size();
            keel::i32 dimsBuf[Dims::kMaxRank];
            keel::usize nDims = 0u;
            for (keel::usize i = 0u; i < ndv; ++i) {
                const keel::i32 d = argcheck::dimArg(dv[i], fnName);
                bool dup = false;
                for (keel::usize j = 0u; j < nDims; ++j)
                    if (dimsBuf[j] == d) dup = true;
                if (dup)
                    throw Error(keel::format("{}: duplicate entries in dimension vector", fnName),
                                0, 0, fnName, "", keel::format_small<96>("numkit:{}:dupVecdim", fnName));
                if (nDims < keel::as<keel::usize>(Dims::kMaxRank))
                    dimsBuf[nDims++] = d;
            }
            Value cur = x;
            for (keel::usize i = 0u; i < nDims; ++i)
                cur = runDim(cur, dimsBuf[i]);
            return cur;
        }
        const keel::i32 dim = argcheck::dimArg(opt0, fnName);
        return runDim(x, dim);
    }
    return runDim(x, 0);
}

} // namespace

Value anyOf(const Value &x, keel::i32 dim, keel::Allocator *mr)
{
    return logicalReduceImpl<true>(x, dim, mr);
}

Value allOf(const Value &x, keel::i32 dim, keel::Allocator *mr)
{
    return logicalReduceImpl<false>(x, dim, mr);
}

Value any(const Value &x, keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    return logicalReduceOpts<true, false>(x, opts, "any", mr);
}

Value all(const Value &x, keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    return logicalReduceOpts<false, true>(x, opts, "all", mr);
}

} // namespace numkit::sys

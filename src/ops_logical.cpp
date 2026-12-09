// src/ops_logical.cpp
//
// Elementwise logical binary operators (logical_and, logical_or, logical_xor).

#include <keel/arena.h>
#include <keel/complex.h>
#include <keel/core.h>
#include <keel/format.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/ref.h>

#include <numkit/sys/broadcast.hpp>
#include <numkit/sys/ops.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/value_factory.hpp>

namespace numkit::sys {
namespace {

[[noreturn]] inline void throwLogicalNanError()
{
    throw Error("NaN values cannot be converted to logicals.");
}

keel::ArrayRef<keel::u8> viewLogicalChecked(const Value &v, keel::ArenaTemp &scratch)
{
    const keel::usize n = v.numel();
    if (v.isLogical())
        return keel::ArrayRef<keel::u8>(v.logicalData(), n);
    if (v.type() == ValueType::DOUBLE) {
        const keel::f64 *d = v.doubleData();
        for (keel::usize i = 0u; i < n; ++i)
            if (keel::is_nan(d[i])) throwLogicalNanError();
        return v.viewLogicalBytes(scratch);
    }
    if (v.type() == ValueType::SINGLE) {
        const keel::f32 *d = v.singleData();
        for (keel::usize i = 0u; i < n; ++i)
            if (keel::is_nan(d[i])) throwLogicalNanError();
        return v.viewLogicalBytes(scratch);
    }
    if (v.type() == ValueType::COMPLEX) {
        const keel::c64 *d = v.complexData();
        auto out = scratch.alloc_slice<keel::u8>(n);
        for (keel::usize i = 0u; i < n; ++i) {
            if (keel::is_nan(d[i].real()) || keel::is_nan(d[i].imag()))
                throwLogicalNanError();
            out[i] = (d[i].real() != 0.0 || d[i].imag() != 0.0) ? 1u : 0u;
        }
        return out.as_ref();
    }
    if (v.type() == ValueType::COMPLEX_SINGLE) {
        const keel::c32 *d = v.complexSingleData();
        auto out = scratch.alloc_slice<keel::u8>(n);
        for (keel::usize i = 0u; i < n; ++i) {
            if (keel::is_nan(d[i].real()) || keel::is_nan(d[i].imag()))
                throwLogicalNanError();
            out[i] = (d[i].real() != 0.0f || d[i].imag() != 0.0f) ? 1u : 0u;
        }
        return out.as_ref();
    }
    return v.viewLogicalBytes(scratch);
}

bool scalarTruth(const Value &v)
{
    if (v.isComplex()) {
        const keel::c64 c = v.toComplex();
        if (keel::is_nan(c.real()) || keel::is_nan(c.imag()))
            throwLogicalNanError();
        return c.real() != 0.0 || c.imag() != 0.0;
    }
    if (v.isLogical())
        return v.logicalData()[0] != 0u;
    const keel::f64 x = v.toScalar();
    if (keel::is_nan(x))
        throwLogicalNanError();
    return x != 0.0;
}

template <typename Op>
Value logicalBinary(const char *opName, Op op,
                    keel::Allocator *mr, const Value &a, const Value &b)
{
    if (a.isScalar() && b.isScalar())
        return Value::logicalScalar(op(scalarTruth(a), scalarTruth(b)), mr);
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    if (a.isScalar()) {
        const bool av = scalarTruth(a);
        const auto bb = viewLogicalChecked(b, scratch);
        auto r = createLike(b, ValueType::LOGICAL, mr);
        keel::u8 *dst = r.logicalDataMut();
        for (keel::usize i = 0u; i < bb.size(); ++i)
            dst[i] = op(av, bb[i] != 0u) ? 1u : 0u;
        return r;
    }
    if (b.isScalar()) {
        const bool bv = scalarTruth(b);
        const auto aa = viewLogicalChecked(a, scratch);
        auto r = createLike(a, ValueType::LOGICAL, mr);
        keel::u8 *dst = r.logicalDataMut();
        for (keel::usize i = 0u; i < aa.size(); ++i)
            dst[i] = op(aa[i] != 0u, bv) ? 1u : 0u;
        return r;
    }
    if (a.dims() == b.dims()) {
        const auto aa = viewLogicalChecked(a, scratch);
        const auto bb = viewLogicalChecked(b, scratch);
        auto r = createLike(a, ValueType::LOGICAL, mr);
        keel::u8 *dst = r.logicalDataMut();
        for (keel::usize i = 0u; i < aa.size(); ++i)
            dst[i] = op(aa[i] != 0u, bb[i] != 0u) ? 1u : 0u;
        return r;
    }
    Dims outD;
    if (!broadcastDimsND(a.dims(), b.dims(), outD))
        throw Error(keel::format("Matrix dimensions must agree for {}. a=[{}x{}], b=[{}x{}]",
                                 opName, a.dims().rows(), a.dims().cols(), b.dims().rows(), b.dims().cols()),
                    0, 0, opName, "", "numkit:binary_ops:dimMismatch");
    auto r = createForDims(outD, ValueType::LOGICAL, mr);
    if (outD.numel() == 0u)
        return r;
    const auto aa = viewLogicalChecked(a, scratch);
    const auto bb = viewLogicalChecked(b, scratch);
    runValueBroadcast(aa.data(), a.dims(), bb.data(), b.dims(), r.logicalDataMut(), outD,
                      [&op](keel::u8 x, keel::u8 y) -> keel::u8 {
                          return op(x != 0u, y != 0u) ? 1u : 0u;
                      });
    return r;
}

} // namespace

Value logical_and(const Value &a, const Value &b, keel::Allocator *mr)
{
    return logicalBinary("&", [](bool x, bool y) { return x && y; }, mr, a, b);
}

Value logical_or(const Value &a, const Value &b, keel::Allocator *mr)
{
    return logicalBinary("|", [](bool x, bool y) { return x || y; }, mr, a, b);
}

Value logical_xor(const Value &a, const Value &b, keel::Allocator *mr)
{
    return logicalBinary("xor", [](bool x, bool y) { return (x || y) && !(x && y); }, mr, a, b);
}

} // namespace numkit::sys

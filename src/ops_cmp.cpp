// src/ops_cmp.cpp
//
// Value-level relational comparisons and logical binary operators (&, |, xor)
// with SIMD fast paths via keel::vmath.

#include <keel/arena.h>
#include <keel/complex.h>
#include <keel/core.h>
#include <keel/format.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/string.h>
#include <keel/vmath.h>

#include <numkit/sys/broadcast.hpp>
#include <numkit/sys/compare.hpp>
#include <numkit/sys/ops.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/shape_ops.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/value_factory.hpp>

namespace numkit::sys {
namespace {

using detail::CmpKind;
using detail::compatibleShape;
using detail::isRealComparable;
using detail::isSupportedScalar;
using detail::isU8Like;
using detail::u8LikeData;

constexpr keel::vmath::CmpOp toVmathCmp(CmpKind op) noexcept
{
    switch (op) {
    case CmpKind::Eq: return keel::vmath::CmpOp::Eq;
    case CmpKind::Ne: return keel::vmath::CmpOp::Ne;
    case CmpKind::Lt: return keel::vmath::CmpOp::Lt;
    case CmpKind::Gt: return keel::vmath::CmpOp::Gt;
    case CmpKind::LE: return keel::vmath::CmpOp::Le;
    case CmpKind::GE: return keel::vmath::CmpOp::Ge;
    }
    return keel::vmath::CmpOp::Eq;
}

Value runArrayVsScalar(keel::vmath::CmpOp op, const Value &arr, const Value &scl, keel::Allocator *mr)
{
    keel::f64 s = 0.0;
    if (!isSupportedScalar(scl, s))
        return Value{};

    const keel::usize n = arr.numel();
    const ValueType at = arr.type();

    if (at == ValueType::DOUBLE) {
        auto r = createLikeUninit(arr, ValueType::LOGICAL, mr);
        if (n > 0u)
            keel::vmath::cmp_vs<keel::f64>(op, arr.doubleData(), s, r.logicalDataMut(), n);
        return r;
    }
    if (at == ValueType::SINGLE) {
        if (scl.type() == ValueType::SINGLE) {
            auto r = createLikeUninit(arr, ValueType::LOGICAL, mr);
            if (n > 0u)
                keel::vmath::cmp_vs<keel::f32>(op, arr.singleData(), scl.singleData()[0], r.logicalDataMut(), n);
            return r;
        }
        const keel::f32 sf = keel::as<keel::f32>(s);
        if (keel::is_nan(s) || keel::as<keel::f64>(sf) == s) {
            auto r = createLikeUninit(arr, ValueType::LOGICAL, mr);
            if (n > 0u)
                keel::vmath::cmp_vs<keel::f32>(op, arr.singleData(), sf, r.logicalDataMut(), n);
            return r;
        }
        return Value{};
    }
    if (isU8Like(arr)) {
        auto r = createLikeUninit(arr, ValueType::LOGICAL, mr);
        if (n > 0u)
            keel::vmath::cmp_int_vs_f64<keel::u8>(op, u8LikeData(arr), s, r.logicalDataMut(), n);
        return r;
    }
    if (at == ValueType::INT32) {
        auto r = createLikeUninit(arr, ValueType::LOGICAL, mr);
        if (n > 0u)
            keel::vmath::cmp_int_vs_f64<keel::i32>(op, arr.int32Data(), s, r.logicalDataMut(), n);
        return r;
    }
    return Value{};
}

Value dispatchFast(CmpKind op, const Value &a, const Value &b, keel::Allocator *mr)
{
    if (!isRealComparable(a) || !isRealComparable(b))
        return Value{};
    if (!compatibleShape(a, b))
        return Value{};
    if (a.isScalar() && b.isScalar())
        return Value{};

    const keel::vmath::CmpOp vop = toVmathCmp(op);
    if (b.isScalar())
        return runArrayVsScalar(vop, a, b, mr);
    if (a.isScalar())
        return runArrayVsScalar(keel::vmath::flip_cmp(vop), b, a, mr);

    const keel::usize n = a.numel();
    const ValueType at = a.type();
    const ValueType bt = b.type();

    if (at == ValueType::DOUBLE && bt == ValueType::DOUBLE) {
        auto r = createLikeUninit(a, ValueType::LOGICAL, mr);
        if (n > 0u)
            keel::vmath::cmp_vv<keel::f64>(vop, a.doubleData(), b.doubleData(), r.logicalDataMut(), n);
        return r;
    }
    if (at == ValueType::SINGLE && bt == ValueType::SINGLE) {
        auto r = createLikeUninit(a, ValueType::LOGICAL, mr);
        if (n > 0u)
            keel::vmath::cmp_vv<keel::f32>(vop, a.singleData(), b.singleData(), r.logicalDataMut(), n);
        return r;
    }
    if (isU8Like(a) && isU8Like(b)) {
        auto r = createLikeUninit(a, ValueType::LOGICAL, mr);
        if (n > 0u)
            keel::vmath::cmp_vv<keel::u8>(vop, u8LikeData(a), u8LikeData(b), r.logicalDataMut(), n);
        return r;
    }
    if (at == ValueType::INT32 && bt == ValueType::INT32) {
        auto r = createLikeUninit(a, ValueType::LOGICAL, mr);
        if (n > 0u)
            keel::vmath::cmp_vv<keel::i32>(vop, a.int32Data(), b.int32Data(), r.logicalDataMut(), n);
        return r;
    }
    return Value{};
}

inline bool applyCmpKind(CmpKind c, keel::f64 x, keel::f64 y)
{
    switch (c) {
    case CmpKind::Eq: return x == y;
    case CmpKind::Ne: return x != y;
    case CmpKind::Lt: return x <  y;
    case CmpKind::Gt: return x >  y;
    case CmpKind::LE: return x <= y;
    case CmpKind::GE: return x >= y;
    }
    return false;
}

Value compareImpl(CmpKind c, const Value &a, const Value &b, keel::Allocator *mr)
{
    if (a.type() == ValueType::EMPTY || b.type() == ValueType::EMPTY) {
        const Value &aa = (a.type() == ValueType::EMPTY) ? Value::Empty : a;
        const Value &bb = (b.type() == ValueType::EMPTY) ? Value::Empty : b;
        return compareImpl(c, aa, bb, mr);
    }
    if (a.isString() || b.isString()) {
        auto toStr = [mr](const Value &v) -> keel::String {
            if (v.isText())
                return v.toString(mr);
            throw Error("Comparison between string and non-string is not supported",
                        0, 0, "compare", "", "numkit:compare:stringType");
        };
        keel::String sa = toStr(a), sb = toStr(b);
        const keel::usize minLen = keel::min(sa.size(), sb.size());
        keel::i32 cmpRes = (minLen > 0u) ? keel::mem_cmp(sa.data(), sb.data(), minLen) : 0;
        if (cmpRes == 0)
            cmpRes = (sa.size() < sb.size()) ? -1 : (sa.size() > sb.size() ? 1 : 0);
        switch (c) {
        case CmpKind::Eq: return Value::logicalScalar(cmpRes == 0, mr);
        case CmpKind::Ne: return Value::logicalScalar(cmpRes != 0, mr);
        case CmpKind::Lt: return Value::logicalScalar(cmpRes <  0, mr);
        case CmpKind::Gt: return Value::logicalScalar(cmpRes >  0, mr);
        case CmpKind::LE: return Value::logicalScalar(cmpRes <= 0, mr);
        case CmpKind::GE: return Value::logicalScalar(cmpRes >= 0, mr);
        }
    }

    if (a.isComplex() || b.isComplex()) {
        auto cmpC = [c](keel::c64 x, keel::c64 y) -> bool {
            switch (c) {
            case CmpKind::Eq: return x.real() == y.real() && x.imag() == y.imag();
            case CmpKind::Ne: return !(x.real() == y.real() && x.imag() == y.imag());
            case CmpKind::Lt: return x.real() <  y.real();
            case CmpKind::Gt: return x.real() >  y.real();
            case CmpKind::LE: return x.real() <= y.real();
            case CmpKind::GE: return x.real() >= y.real();
            }
            return false;
        };
        if (a.isScalar() && b.isScalar())
            return Value::logicalScalar(cmpC(a.toComplex(), b.toComplex()), mr);
        keel::ArenaTemp scratch = keel::get_scratch(mr);
        if (a.isScalar()) {
            const keel::c64 ca = a.toComplex();
            const auto bv = b.viewComplex(scratch);
            auto r = createLikeUninit(b, ValueType::LOGICAL, mr);
            keel::u8 *dst = r.logicalDataMut();
            for (keel::usize i = 0u; i < b.numel(); ++i)
                dst[i] = cmpC(ca, bv[i]) ? 1u : 0u;
            return r;
        }
        if (b.isScalar()) {
            const keel::c64 cb = b.toComplex();
            const auto av = a.viewComplex(scratch);
            auto r = createLikeUninit(a, ValueType::LOGICAL, mr);
            keel::u8 *dst = r.logicalDataMut();
            for (keel::usize i = 0u; i < a.numel(); ++i)
                dst[i] = cmpC(av[i], cb) ? 1u : 0u;
            return r;
        }
        if (a.dims() != b.dims())
            throw Error(keel::format("Matrix dimensions must agree for comparison. a=[{}x{}], b=[{}x{}]",
                                     a.dims().rows(), a.dims().cols(), b.dims().rows(), b.dims().cols()),
                        0, 0, "compareImpl", "", "numkit:compare:dimMismatch");
        const auto av = a.viewComplex(scratch);
        const auto bv = b.viewComplex(scratch);
        auto r = createLikeUninit(a, ValueType::LOGICAL, mr);
        keel::u8 *dst = r.logicalDataMut();
        for (keel::usize i = 0u; i < a.numel(); ++i)
            dst[i] = cmpC(av[i], bv[i]) ? 1u : 0u;
        return r;
    }

    {
        Value r = dispatchFast(c, a, b, mr);
        if (!r.isUnset()) return r;
    }

    if (a.isScalar() && b.isScalar())
        return Value::logicalScalar(applyCmpKind(c, a.toScalar(), b.toScalar()), mr);

    if (a.isScalar() && b.isEmpty())
        return createLike(b, ValueType::LOGICAL, mr);
    if (b.isScalar() && a.isEmpty())
        return createLike(a, ValueType::LOGICAL, mr);

    Dims outD;
    if (!broadcastDimsND(a.dims(), b.dims(), outD)) {
        if (a.dims().ndim() >= 4 || b.dims().ndim() >= 4)
            throw Error("ND dimensions must broadcast for comparison: each axis must match or be 1",
                        0, 0, "compare", "", "numkit:dimagree");
        if (a.dims().is3D() || b.dims().is3D())
            throw Error("3D dimensions must broadcast for comparison: each axis must match or be 1",
                        0, 0, "compare", "", "numkit:dimagree");
        throw Error(keel::format("Matrix dimensions must agree for comparison. a=[{}x{}], b=[{}x{}]",
                                 a.dims().rows(), a.dims().cols(), b.dims().rows(), b.dims().cols()),
                    0, 0, "compare", "", "numkit:compare:dimMismatch");
    }
    if (outD.numel() == 0u)
        return createForDims(outD, ValueType::LOGICAL, mr);

    auto r = createForDimsUninit(outD, ValueType::LOGICAL, mr);
    keel::u8 *dst = r.logicalDataMut();
    if (a.type() == ValueType::DOUBLE && b.type() == ValueType::DOUBLE) {
        runValueBroadcast(a.doubleData(), a.dims(), b.doubleData(), b.dims(), dst, outD,
                          [c](keel::f64 x, keel::f64 y) -> keel::u8 {
                              return applyCmpKind(c, x, y) ? 1u : 0u;
                          });
        return r;
    }
    if (a.type() == ValueType::SINGLE && b.type() == ValueType::SINGLE) {
        runValueBroadcast(a.singleData(), a.dims(), b.singleData(), b.dims(), dst, outD,
                          [c](keel::f32 x, keel::f32 y) -> keel::u8 {
                              return applyCmpKind(c, keel::as<keel::f64>(x), keel::as<keel::f64>(y)) ? 1u : 0u;
                          });
        return r;
    }

    keel::ArenaTemp scratch = keel::get_scratch(mr);
    const auto av = a.viewDouble(scratch);
    const auto bv = b.viewDouble(scratch);
    runValueBroadcast(av.data(), a.dims(), bv.data(), b.dims(), dst, outD,
                      [c](keel::f64 x, keel::f64 y) -> keel::u8 {
                          return applyCmpKind(c, x, y) ? 1u : 0u;
                      });
    return r;
}

} // namespace

Value eqFast(const Value &a, const Value &b, keel::Allocator *mr) { return dispatchFast(CmpKind::Eq, a, b, mr); }
Value neFast(const Value &a, const Value &b, keel::Allocator *mr) { return dispatchFast(CmpKind::Ne, a, b, mr); }
Value ltFast(const Value &a, const Value &b, keel::Allocator *mr) { return dispatchFast(CmpKind::Lt, a, b, mr); }
Value gtFast(const Value &a, const Value &b, keel::Allocator *mr) { return dispatchFast(CmpKind::Gt, a, b, mr); }
Value leFast(const Value &a, const Value &b, keel::Allocator *mr) { return dispatchFast(CmpKind::LE, a, b, mr); }
Value geFast(const Value &a, const Value &b, keel::Allocator *mr) { return dispatchFast(CmpKind::GE, a, b, mr); }

Value eq(const Value &a, const Value &b, keel::Allocator *mr) { return compareImpl(CmpKind::Eq, a, b, mr); }
Value ne(const Value &a, const Value &b, keel::Allocator *mr) { return compareImpl(CmpKind::Ne, a, b, mr); }
Value lt(const Value &a, const Value &b, keel::Allocator *mr) { return compareImpl(CmpKind::Lt, a, b, mr); }
Value gt(const Value &a, const Value &b, keel::Allocator *mr) { return compareImpl(CmpKind::Gt, a, b, mr); }
Value le(const Value &a, const Value &b, keel::Allocator *mr) { return compareImpl(CmpKind::LE, a, b, mr); }
Value ge(const Value &a, const Value &b, keel::Allocator *mr) { return compareImpl(CmpKind::GE, a, b, mr); }

} // namespace numkit::sys

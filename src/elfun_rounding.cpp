// src/elfun_rounding.cpp
//
// Magnitude, sign, rounding (abs, floor, ceil, round, fix, sign, subplus).

#include <keel/complex.h>
#include <keel/core.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/string.h>
#include <keel/vmath.h>

#include <numkit/sys/coercions.hpp>
#include <numkit/sys/elfun.hpp>
#include <numkit/sys/elfun_hint.hpp>
#include <numkit/sys/tensor_dispatch.hpp>
#include <numkit/value/argcheck.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/value_factory.hpp>

#include "elfun_dispatch.hpp"

namespace numkit::sys {
namespace {

inline keel::f64 roundNScalar(keel::f64 v, keel::i32 n, bool significant) noexcept
{
    if (!keel::is_finite(v))
        return v;
    keel::i32 digits = n;
    if (significant) {
        if (v == 0.0)
            return 0.0;
        digits = n - keel::as<keel::i32>(keel::floor(keel::log10(keel::abs(v)))) - 1;
    }
    const keel::f64 f = keel::pow(10.0, digits);
    return keel::round(v * f) / f;
}

template <typename F32BatchFn, typename F64BatchFn, typename ScalarF64Fn>
Value roundLikeDispatchHint(const Value &x, Value *hint,
                            F32BatchFn f32Fn, F64BatchFn f64Fn,
                            ScalarF64Fn scalarFn, keel::Allocator *mr)
{
    if (isIntegerType(x.type()))
        return copyIntegerSameClass(x, mr);
    if (x.isComplex()) {
        auto cxOp = [scalarFn](const keel::c64 &z) {
            return keel::c64(scalarFn(z.real()), scalarFn(z.imag()));
        };
        return elfun_detail::dispatchComplexScalarLoop(x, hint, cxOp, mr);
    }
    return elfun_detail::dispatchRealOnlyUnary(x, hint, f32Fn, f64Fn, scalarFn, mr);
}

} // namespace

Value abs(const Value &x, Value *hint, keel::Allocator *mr)
{
    if (isIntegerType(x.type()))
        return absIntegerSaturate(x, mr);

    if (x.type() == ValueType::COMPLEX_SINGLE) {
        Value r = elfun_detail::allocOrSteal(x, ValueType::SINGLE, hint, mr);
        if (r.numel() > 0u)
            keel::vmath::abs<keel::c32>(x.complexSingleData(), r.singleDataMut(), r.numel());
        return r;
    }
    if (x.type() == ValueType::COMPLEX) {
        if (x.isScalar())
            return Value::scalar(keel::abs(x.toComplex()), mr);
        Value r = elfun_detail::allocOrSteal(x, ValueType::DOUBLE, hint, mr);
        if (r.numel() > 0u)
            keel::vmath::abs<keel::c64>(x.complexData(), r.doubleDataMut(), r.numel());
        return r;
    }

    if (x.type() == ValueType::SINGLE) {
        Value r = elfun_detail::allocOrSteal(x, ValueType::SINGLE, hint, mr);
        if (r.numel() > 0u)
            keel::vmath::abs(x.singleData(), r.singleDataMut(), r.numel());
        return r;
    }

    if (x.type() == ValueType::LOGICAL || x.type() == ValueType::CHAR) {
        Value r = elfun_detail::allocOrSteal(x, ValueType::DOUBLE, hint, mr);
        const keel::usize n = r.numel();
        if (n == 0u)
            return r;
        keel::f64 *out = r.doubleDataMut();
        if (x.type() == ValueType::LOGICAL) {
            const auto *in = x.logicalData();
            for (keel::usize i = 0u; i < n; ++i)
                out[i] = in[i] ? 1.0 : 0.0;
        } else {
            const auto *in = x.charData();
            for (keel::usize i = 0u; i < n; ++i)
                out[i] = keel::as<keel::f64>(keel::as<keel::u8>(in[i]));
        }
        return r;
    }

    if (x.isScalar())
        return Value::scalar(keel::abs(x.toScalar()), mr);

    Value r = elfun_detail::allocOrSteal(x, ValueType::DOUBLE, hint, mr);
    if (r.numel() > 0u)
        keel::vmath::abs(x.doubleData(), r.doubleDataMut(), r.numel());
    return r;
}

Value floor(const Value &x, Value *hint, keel::Allocator *mr)
{
    return roundLikeDispatchHint(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::floor(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::floor(in, out, n); },
        [](keel::f64 v) { return keel::floor(v); },
        mr);
}

Value ceil(const Value &x, Value *hint, keel::Allocator *mr)
{
    return roundLikeDispatchHint(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::ceil(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::ceil(in, out, n); },
        [](keel::f64 v) { return keel::ceil(v); },
        mr);
}

Value round(const Value &x, Value *hint, keel::Allocator *mr)
{
    return roundLikeDispatchHint(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::round(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::round(in, out, n); },
        [](keel::f64 v) { return keel::round(v); },
        mr);
}

Value fix(const Value &x, Value *hint, keel::Allocator *mr)
{
    return roundLikeDispatchHint(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::trunc(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::trunc(in, out, n); },
        [](keel::f64 v) { return keel::trunc(v); },
        mr);
}

Value roundN(const Value &x, keel::i32 n, bool significant, keel::Allocator *mr)
{
    return unaryDouble(x, [n, significant](keel::f64 v) { return roundNScalar(v, n, significant); }, mr);
}

Value round(const Value &x, const Value &n, const Value &type, keel::Allocator *mr)
{
    if (n.isUnset() || n.isEmpty())
        return round(x, nullptr, mr);
    const keel::i32 digits = argcheck::expectedInteger(
        argcheck::expectedReal(n, 2u, "digits", "round"), 2u, "digits", "round");
    bool significant = false;
    if (!type.isUnset() && type.isText()) {
        keel::String s = type.toString();
        s.to_ascii_lower_in_place();
        if      (s == "significant") significant = true;
        else if (s == "decimals")    significant = false;
        else
            throw Error("round: type must be 'decimals' or 'significant'",
                         0, 0, "round", "", "numkit:round:badType");
    }
    if (significant && digits < 1)
        throw Error("round: N must be >= 1 for 'significant'",
                     0, 0, "round", "", "numkit:round:badN");
    return roundN(x, digits, significant, mr);
}

Value sign(const Value &x, Value *hint, keel::Allocator *mr)
{
    auto signOp = [](keel::f64 v) {
        return keel::is_nan(v) ? v : (v > 0.0) ? 1.0 : (v < 0.0 ? -1.0 : 0.0);
    };
    if (x.type() == ValueType::COMPLEX_SINGLE) {
        Value out = elfun_detail::allocOrSteal(x, ValueType::COMPLEX_SINGLE, hint, mr);
        if (out.numel() > 0u)
            keel::vmath::sign<keel::c32>(x.complexSingleData(), out.complexSingleDataMut(), out.numel());
        return out;
    }
    if (x.type() == ValueType::COMPLEX) {
        if (x.isScalar()) {
            const keel::c64 z = x.toComplex();
            const keel::f64 m = keel::abs(z);
            return Value::complexScalar(m == 0.0 ? keel::c64(0.0, 0.0) : z / m, mr);
        }
        Value out = elfun_detail::allocOrSteal(x, ValueType::COMPLEX, hint, mr);
        if (out.numel() > 0u)
            keel::vmath::sign<keel::c64>(x.complexData(), out.complexDataMut(), out.numel());
        return out;
    }
    if (isIntegerType(x.type())) {
        Value d = unaryDouble(toDoubleArray(x, mr), signOp, mr);
        return Value::convertSaturateRound(d, x.type(), mr);
    }
    return elfun_detail::dispatchRealOnlyUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::sign(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::sign(in, out, n); },
        signOp,
        mr);
}

Value subplus(const Value &x, Value *hint, keel::Allocator *mr)
{
    auto spOp = [](keel::f64 v) { return keel::is_nan(v) ? v : keel::max(v, 0.0); };
    if (x.type() == ValueType::DOUBLE && !x.isScalar()) {
        Value r = elfun_detail::allocOrSteal(x, ValueType::DOUBLE, hint, mr);
        const keel::usize n = r.numel();
        const keel::f64 *src = x.doubleData();
        keel::f64 *dst = r.doubleDataMut();
        for (keel::usize i = 0u; i < n; ++i)
            dst[i] = spOp(src[i]);
        return r;
    }
    return unaryDouble(x, spOp, mr);
}

#define NUMKIT_SYS_UNARY_FWD(fn) \
    Value fn(const Value &x, keel::Allocator *mr) { return fn(x, nullptr, mr); }
NUMKIT_SYS_UNARY_FWD(abs)
NUMKIT_SYS_UNARY_FWD(floor)
NUMKIT_SYS_UNARY_FWD(ceil)
NUMKIT_SYS_UNARY_FWD(round)
NUMKIT_SYS_UNARY_FWD(fix)
NUMKIT_SYS_UNARY_FWD(sign)
NUMKIT_SYS_UNARY_FWD(subplus)
#undef NUMKIT_SYS_UNARY_FWD

} // namespace numkit::sys

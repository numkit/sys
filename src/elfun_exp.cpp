// src/elfun_exp.cpp
//
// Exponentials, logarithms, and roots backed by keel::vmath.

#include <keel/complex.h>
#include <keel/core.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/vmath.h>

#include <numkit/sys/elfun.hpp>
#include <numkit/sys/elfun_hint.hpp>
#include <numkit/sys/tensor_dispatch.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/value_factory.hpp>

#include "elfun_branch_cuts.hpp"
#include "elfun_dispatch.hpp"

namespace numkit::sys {
namespace {

inline bool inNonNegDomain(keel::f64 v) noexcept
{
    return keel::is_nan(v) || (v >= 0.0);
}

inline bool inGeMinusOneDomain(keel::f64 v) noexcept
{
    return keel::is_nan(v) || (v >= -1.0);
}

} // namespace

Value exp(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTotalSimdCxUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::exp(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::exp(in, out, n); },
        [](const auto *in, auto *out, keel::usize n) { keel::vmath::exp(in, out, n); },
        [](keel::f64 v) { return keel::exp(v); },
        [](const keel::c64 &c) { return keel::exp(c); },
        mr);
}

Value expm1(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTotalSimdCxUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::expm1(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::expm1(in, out, n); },
        [](const auto *in, auto *out, keel::usize n) { keel::vmath::expm1(in, out, n); },
        [](keel::f64 v) { return keel::expm1(v); },
        [](const keel::c64 &c) { return keel::expm1(c); },
        mr);
}

Value log(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTryDomainSimdCxUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { return keel::vmath::try_log(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { return keel::vmath::try_log(in, out, n); },
        [](const auto *in, auto *out, keel::usize n) { keel::vmath::log(in, out, n); },
        inNonNegDomain,
        [](keel::f64 v) { return keel::log(v); },
        elfun_detail::logRealToComplex,
        [](const keel::c64 &c) { return keel::log(c); },
        mr);
}

Value log2(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTryDomainSimdCxUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { return keel::vmath::try_log2(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { return keel::vmath::try_log2(in, out, n); },
        [](const auto *in, auto *out, keel::usize n) { keel::vmath::log2(in, out, n); },
        inNonNegDomain,
        [](keel::f64 v) { return keel::log2(v); },
        elfun_detail::log2RealToComplex,
        [](const keel::c64 &c) { return keel::log2(c); },
        mr);
}

Value log10(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTryDomainSimdCxUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { return keel::vmath::try_log10(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { return keel::vmath::try_log10(in, out, n); },
        [](const auto *in, auto *out, keel::usize n) { keel::vmath::log10(in, out, n); },
        inNonNegDomain,
        [](keel::f64 v) { return keel::log10(v); },
        elfun_detail::log10RealToComplex,
        [](const keel::c64 &c) { return keel::log10(c); },
        mr);
}

Value log1p(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTryDomainSimdCxUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { return keel::vmath::try_log1p(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { return keel::vmath::try_log1p(in, out, n); },
        [](const auto *in, auto *out, keel::usize n) { keel::vmath::log1p(in, out, n); },
        inGeMinusOneDomain,
        [](keel::f64 v) { return keel::log1p(v); },
        elfun_detail::log1pRealToComplex,
        [](const keel::c64 &c) { return keel::log1p(c); },
        mr);
}

Value sqrt(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTryDomainSimdCxUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { return keel::vmath::try_sqrt(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { return keel::vmath::try_sqrt(in, out, n); },
        [](const auto *in, auto *out, keel::usize n) { keel::vmath::sqrt(in, out, n); },
        inNonNegDomain,
        [](keel::f64 v) { return keel::sqrt(v); },
        elfun_detail::sqrtRealToComplex,
        [](const keel::c64 &c) { return keel::sqrt(c); },
        mr);
}

Value cbrt(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTotalUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::cbrt(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::cbrt(in, out, n); },
        [](keel::f64 v) { return keel::cbrt(v); },
        [](const keel::c64 &c) { return keel::pow(c, 1.0 / 3.0); },
        mr);
}

Value pow2(const Value &y, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchRealOnlyUnary(
        y, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::exp2(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::exp2(in, out, n); },
        [](keel::f64 v) { return keel::exp2(v); },
        mr);
}

Value reallog(const Value &x, Value *hint, keel::Allocator *mr)
{
    auto scalarOp = [](keel::f64 v) {
        if (v < 0.0)
            throw Error("reallog produced complex result — use log(...) instead");
        return keel::log(v);
    };
    if (!x.isComplex()) {
        if (x.type() == ValueType::SINGLE) {
            if (x.numel() == 0u)
                return createLike(x, ValueType::SINGLE, mr);
            Value r = elfun_detail::allocOrSteal(x, ValueType::SINGLE, hint, mr);
            if (!keel::vmath::try_log(x.singleData(), r.singleDataMut(), r.numel()))
                throw Error("reallog produced complex result — use log(...) instead");
            return r;
        }
        if (x.type() == ValueType::DOUBLE && !x.isScalar()) {
            if (x.numel() == 0u)
                return createLike(x, ValueType::DOUBLE, mr);
            Value r = elfun_detail::allocOrSteal(x, ValueType::DOUBLE, hint, mr);
            if (!keel::vmath::try_log(x.doubleData(), r.doubleDataMut(), r.numel()))
                throw Error("reallog produced complex result — use log(...) instead");
            return r;
        }
    }
    return unaryDouble(x, scalarOp, mr);
}

Value realsqrt(const Value &x, Value *hint, keel::Allocator *mr)
{
    auto scalarOp = [](keel::f64 v) {
        if (v < 0.0)
            throw Error("realsqrt produced complex result — use sqrt(...) instead");
        return keel::sqrt(v);
    };
    if (!x.isComplex()) {
        if (x.type() == ValueType::SINGLE) {
            if (x.numel() == 0u)
                return createLike(x, ValueType::SINGLE, mr);
            Value r = elfun_detail::allocOrSteal(x, ValueType::SINGLE, hint, mr);
            if (!keel::vmath::try_sqrt(x.singleData(), r.singleDataMut(), r.numel()))
                throw Error("realsqrt produced complex result — use sqrt(...) instead");
            return r;
        }
        if (x.type() == ValueType::DOUBLE && !x.isScalar()) {
            if (x.numel() == 0u)
                return createLike(x, ValueType::DOUBLE, mr);
            Value r = elfun_detail::allocOrSteal(x, ValueType::DOUBLE, hint, mr);
            if (!keel::vmath::try_sqrt(x.doubleData(), r.doubleDataMut(), r.numel()))
                throw Error("realsqrt produced complex result — use sqrt(...) instead");
            return r;
        }
    }
    return unaryDouble(x, scalarOp, mr);
}

#define NUMKIT_SYS_UNARY_FWD(fn) \
    Value fn(const Value &x, keel::Allocator *mr) { return fn(x, nullptr, mr); }
NUMKIT_SYS_UNARY_FWD(exp)
NUMKIT_SYS_UNARY_FWD(expm1)
NUMKIT_SYS_UNARY_FWD(log)
NUMKIT_SYS_UNARY_FWD(log2)
NUMKIT_SYS_UNARY_FWD(log10)
NUMKIT_SYS_UNARY_FWD(log1p)
NUMKIT_SYS_UNARY_FWD(sqrt)
NUMKIT_SYS_UNARY_FWD(cbrt)
NUMKIT_SYS_UNARY_FWD(pow2)
NUMKIT_SYS_UNARY_FWD(reallog)
NUMKIT_SYS_UNARY_FWD(realsqrt)
#undef NUMKIT_SYS_UNARY_FWD

} // namespace numkit::sys

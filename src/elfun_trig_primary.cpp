// src/elfun_trig_primary.cpp
//
// Primary radian, degree, pi-scaled, and hyperbolic trigonometric functions.

#include <keel/complex.h>
#include <keel/core.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/vmath.h>

#include <numkit/sys/elfun.hpp>
#include <numkit/sys/elfun_hint.hpp>
#include <numkit/value/value.hpp>

#include "elfun_branch_cuts.hpp"
#include "elfun_dispatch.hpp"

namespace numkit::sys {
namespace {

inline bool inUnitDomain(keel::f64 v) noexcept
{
    return keel::is_nan(v) || (v >= -1.0 && v <= 1.0);
}

inline bool inGeOneDomain(keel::f64 v) noexcept
{
    return keel::is_nan(v) || (v >= 1.0);
}

} // namespace

Value sin(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTotalSimdCxUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::sin(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::sin(in, out, n); },
        [](const auto *in, auto *out, keel::usize n) { keel::vmath::sin(in, out, n); },
        [](keel::f64 v) { return keel::sin(v); },
        [](const keel::c64 &c) { return keel::sin(c); },
        mr);
}

Value cos(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTotalSimdCxUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::cos(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::cos(in, out, n); },
        [](const auto *in, auto *out, keel::usize n) { keel::vmath::cos(in, out, n); },
        [](keel::f64 v) { return keel::cos(v); },
        [](const keel::c64 &c) { return keel::cos(c); },
        mr);
}

Value tan(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTotalSimdCxUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::tan(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::tan(in, out, n); },
        [](const auto *in, auto *out, keel::usize n) { keel::vmath::tan(in, out, n); },
        [](keel::f64 v) { return keel::tan(v); },
        [](const keel::c64 &c) { return keel::tan(c); },
        mr);
}

Value asin(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTryDomainSimdCxUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { return keel::vmath::try_asin(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { return keel::vmath::try_asin(in, out, n); },
        [](const auto *in, auto *out, keel::usize n) { keel::vmath::asin(in, out, n); },
        inUnitDomain,
        [](keel::f64 v) { return keel::asin(v); },
        elfun_detail::asinRealToComplex,
        [](const keel::c64 &c) { return keel::asin(c); },
        mr);
}

Value acos(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTryDomainSimdCxUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { return keel::vmath::try_acos(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { return keel::vmath::try_acos(in, out, n); },
        [](const auto *in, auto *out, keel::usize n) { keel::vmath::acos(in, out, n); },
        inUnitDomain,
        [](keel::f64 v) { return keel::acos(v); },
        elfun_detail::acosRealToComplex,
        [](const keel::c64 &c) { return keel::acos(c); },
        mr);
}

Value atan(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTotalSimdCxUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::atan(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::atan(in, out, n); },
        [](const auto *in, auto *out, keel::usize n) { keel::vmath::atan(in, out, n); },
        [](keel::f64 v) { return keel::atan(v); },
        [](const keel::c64 &c) { return keel::atan(c); },
        mr);
}

Value atan2(const Value &y, const Value &x, keel::Allocator *mr)
{
    return elfun_detail::dispatchRealBinarySameOrBroadcast(
        y, x,
        [](const keel::f32 *yy, const keel::f32 *xx, keel::f32 *out, keel::usize n) {
            keel::vmath::atan2(yy, xx, out, n);
        },
        [](const keel::f64 *yy, const keel::f64 *xx, keel::f64 *out, keel::usize n) {
            keel::vmath::atan2(yy, xx, out, n);
        },
        [](keel::f64 yy, keel::f64 xx) { return keel::atan2(yy, xx); },
        mr);
}

Value hypot(const Value &a, const Value &b, keel::Allocator *mr)
{
    return elfun_detail::dispatchRealBinarySameOrBroadcast(
        a, b,
        [](const keel::f32 *aa, const keel::f32 *bb, keel::f32 *out, keel::usize n) {
            keel::vmath::hypot(aa, bb, out, n);
        },
        [](const keel::f64 *aa, const keel::f64 *bb, keel::f64 *out, keel::usize n) {
            keel::vmath::hypot(aa, bb, out, n);
        },
        [](keel::f64 aa, keel::f64 bb) { return keel::hypot(aa, bb); },
        mr);
}

Value sinh(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTotalSimdCxUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::sinh(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::sinh(in, out, n); },
        [](const auto *in, auto *out, keel::usize n) { keel::vmath::sinh(in, out, n); },
        [](keel::f64 v) { return keel::sinh(v); },
        [](const keel::c64 &c) { return keel::sinh(c); },
        mr);
}

Value cosh(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTotalSimdCxUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::cosh(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::cosh(in, out, n); },
        [](const auto *in, auto *out, keel::usize n) { keel::vmath::cosh(in, out, n); },
        [](keel::f64 v) { return keel::cosh(v); },
        [](const keel::c64 &c) { return keel::cosh(c); },
        mr);
}

Value tanh(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTotalSimdCxUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::tanh(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::tanh(in, out, n); },
        [](const auto *in, auto *out, keel::usize n) { keel::vmath::tanh(in, out, n); },
        [](keel::f64 v) { return keel::tanh(v); },
        [](const keel::c64 &c) { return keel::tanh(c); },
        mr);
}

Value asinh(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTotalSimdCxUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::asinh(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::asinh(in, out, n); },
        [](const auto *in, auto *out, keel::usize n) { keel::vmath::asinh(in, out, n); },
        [](keel::f64 v) { return keel::asinh(v); },
        [](const keel::c64 &c) { return keel::asinh(c); },
        mr);
}

Value acosh(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTryDomainSimdCxUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { return keel::vmath::try_acosh(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { return keel::vmath::try_acosh(in, out, n); },
        [](const auto *in, auto *out, keel::usize n) { keel::vmath::acosh(in, out, n); },
        inGeOneDomain,
        [](keel::f64 v) { return keel::acosh(v); },
        elfun_detail::acoshRealToComplex,
        [](const keel::c64 &c) { return keel::acosh(c); },
        mr);
}

Value atanh(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTryDomainSimdCxUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { return keel::vmath::try_atanh(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { return keel::vmath::try_atanh(in, out, n); },
        [](const auto *in, auto *out, keel::usize n) { keel::vmath::atanh(in, out, n); },
        inUnitDomain,
        [](keel::f64 v) { return keel::atanh(v); },
        elfun_detail::atanhRealToComplex,
        [](const keel::c64 &c) { return keel::atanh(c); },
        mr);
}

Value sind(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTotalUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::sind(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::sind(in, out, n); },
        [](keel::f64 v) { return keel::sind(v); },
        [](const keel::c64 &c) { return keel::sin(c * keel::deg_to_rad(1.0)); },
        mr);
}

Value cosd(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTotalUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::cosd(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::cosd(in, out, n); },
        [](keel::f64 v) { return keel::cosd(v); },
        [](const keel::c64 &c) { return keel::cos(c * keel::deg_to_rad(1.0)); },
        mr);
}

Value tand(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTotalUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::tand(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::tand(in, out, n); },
        [](keel::f64 v) { return keel::tand(v); },
        [](const keel::c64 &c) { return keel::tan(c * keel::deg_to_rad(1.0)); },
        mr);
}

Value asind(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTotalUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::asind(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::asind(in, out, n); },
        [](keel::f64 v) { return keel::asind(v); },
        [](const keel::c64 &c) { return keel::asin(c) * keel::rad_to_deg(1.0); },
        mr);
}

Value acosd(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTotalUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::acosd(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::acosd(in, out, n); },
        [](keel::f64 v) { return keel::acosd(v); },
        [](const keel::c64 &c) { return keel::acos(c) * keel::rad_to_deg(1.0); },
        mr);
}

Value atand(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTotalUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::atand(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::atand(in, out, n); },
        [](keel::f64 v) { return keel::atand(v); },
        [](const keel::c64 &c) { return keel::atan(c) * keel::rad_to_deg(1.0); },
        mr);
}

Value atan2d(const Value &y, const Value &x, keel::Allocator *mr)
{
    return elfun_detail::dispatchRealBinarySameOrBroadcast(
        y, x,
        [](const keel::f32 *yy, const keel::f32 *xx, keel::f32 *out, keel::usize n) {
            keel::vmath::atan2d(yy, xx, out, n);
        },
        [](const keel::f64 *yy, const keel::f64 *xx, keel::f64 *out, keel::usize n) {
            keel::vmath::atan2d(yy, xx, out, n);
        },
        [](keel::f64 yy, keel::f64 xx) { return keel::atan2d(yy, xx); },
        mr);
}

Value sinpi(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTotalUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::sinpi(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::sinpi(in, out, n); },
        [](keel::f64 v) { return keel::sinpi(v); },
        [](const keel::c64 &c) { return keel::sin(keel::kPi * c); },
        mr);
}

Value cospi(const Value &x, Value *hint, keel::Allocator *mr)
{
    return elfun_detail::dispatchTotalUnary(
        x, hint,
        [](const keel::f32 *in, keel::f32 *out, keel::usize n) { keel::vmath::cospi(in, out, n); },
        [](const keel::f64 *in, keel::f64 *out, keel::usize n) { keel::vmath::cospi(in, out, n); },
        [](keel::f64 v) { return keel::cospi(v); },
        [](const keel::c64 &c) { return keel::cos(keel::kPi * c); },
        mr);
}

#define NUMKIT_SYS_UNARY_FWD(fn) \
    Value fn(const Value &x, keel::Allocator *mr) { return fn(x, nullptr, mr); }
NUMKIT_SYS_UNARY_FWD(sin)
NUMKIT_SYS_UNARY_FWD(cos)
NUMKIT_SYS_UNARY_FWD(tan)
NUMKIT_SYS_UNARY_FWD(asin)
NUMKIT_SYS_UNARY_FWD(acos)
NUMKIT_SYS_UNARY_FWD(atan)
NUMKIT_SYS_UNARY_FWD(sinh)
NUMKIT_SYS_UNARY_FWD(cosh)
NUMKIT_SYS_UNARY_FWD(tanh)
NUMKIT_SYS_UNARY_FWD(asinh)
NUMKIT_SYS_UNARY_FWD(acosh)
NUMKIT_SYS_UNARY_FWD(atanh)
NUMKIT_SYS_UNARY_FWD(sind)
NUMKIT_SYS_UNARY_FWD(cosd)
NUMKIT_SYS_UNARY_FWD(tand)
NUMKIT_SYS_UNARY_FWD(asind)
NUMKIT_SYS_UNARY_FWD(acosd)
NUMKIT_SYS_UNARY_FWD(atand)
NUMKIT_SYS_UNARY_FWD(sinpi)
NUMKIT_SYS_UNARY_FWD(cospi)
#undef NUMKIT_SYS_UNARY_FWD

} // namespace numkit::sys

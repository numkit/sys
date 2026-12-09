// include/numkit/sys/elfun.hpp
//
// L0 elementary mathematical functions over `numkit::Value`: trigonometry,
// hyperbolics, angle conversions, coordinate transforms, exp/log/roots,
// complex helpers, and rounding/modulo/remainder.
#pragma once

#include <keel/core.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/ref.h>

#include <numkit/sys/elfun_hint.hpp>
#include <numkit/value/value.hpp>

namespace numkit::sys {

// ── Trigonometry (Radians, Degrees, Pi-scaled) ───────────────────────────
[[nodiscard]] Value sin(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value cos(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value tan(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value asin(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value acos(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value atan(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value atan2(const Value &y, const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value sec(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value csc(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value cot(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value asec(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value acsc(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value acot(const Value &x, keel::Allocator *mr = nullptr);

[[nodiscard]] Value sind(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value cosd(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value tand(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value asind(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value acosd(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value atand(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value atan2d(const Value &y, const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value secd(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value cscd(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value cotd(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value asecd(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value acscd(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value acotd(const Value &x, keel::Allocator *mr = nullptr);

[[nodiscard]] Value sinpi(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value cospi(const Value &x, keel::Allocator *mr = nullptr);

[[nodiscard]] Value deg2rad(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value rad2deg(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value wrapToPi(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value wrapTo2Pi(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value wrapTo180(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value wrapTo360(const Value &x, keel::Allocator *mr = nullptr);

// ── Hyperbolic Functions ─────────────────────────────────────────────────
[[nodiscard]] Value sinh(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value cosh(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value tanh(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value asinh(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value acosh(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value atanh(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value sech(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value csch(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value coth(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value asech(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value acsch(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value acoth(const Value &x, keel::Allocator *mr = nullptr);

// ── Coordinate Transforms ────────────────────────────────────────────────
struct PolarPair { Value theta; Value rho; };
struct CylTriple { Value theta; Value rho; Value z; };
struct CartPair { Value x; Value y; };
struct CartTriple { Value x; Value y; Value z; };
struct SphTriple { Value az; Value el; Value r; };

[[nodiscard]] PolarPair cart2pol(const Value &x, const Value &y, keel::Allocator *mr = nullptr);
[[nodiscard]] CylTriple cart2pol(const Value &x, const Value &y, const Value &z, keel::Allocator *mr = nullptr);
[[nodiscard]] CartPair pol2cart(const Value &theta, const Value &rho, keel::Allocator *mr = nullptr);
[[nodiscard]] CartTriple pol2cart(const Value &theta, const Value &rho, const Value &z, keel::Allocator *mr = nullptr);
[[nodiscard]] SphTriple cart2sph(const Value &x, const Value &y, const Value &z, keel::Allocator *mr = nullptr);
[[nodiscard]] CartTriple sph2cart(const Value &az, const Value &el, const Value &r, keel::Allocator *mr = nullptr);

[[nodiscard]] Value cart2pol(keel::ArrayRef<Value> args, keel::Allocator *mr = nullptr);
[[nodiscard]] Value pol2cart(keel::ArrayRef<Value> args, keel::Allocator *mr = nullptr);
[[nodiscard]] Value cart2sph(keel::ArrayRef<Value> args, keel::Allocator *mr = nullptr);
[[nodiscard]] Value sph2cart(keel::ArrayRef<Value> args, keel::Allocator *mr = nullptr);

void cart2pol(const Value &x, const Value &y, const Value &z, keel::MutArrayRef<Value> outs, keel::Allocator *mr = nullptr);
void pol2cart(const Value &theta, const Value &rho, const Value &z, keel::MutArrayRef<Value> outs, keel::Allocator *mr = nullptr);
void cart2sph(const Value &x, const Value &y, const Value &z, keel::MutArrayRef<Value> outs, keel::Allocator *mr = nullptr);
void sph2cart(const Value &az, const Value &el, const Value &r, keel::MutArrayRef<Value> outs, keel::Allocator *mr = nullptr);

// ── Exponentials, Logarithms & Roots ─────────────────────────────────────
[[nodiscard]] Value exp(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value expm1(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value log(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value log10(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value log2(const Value &x, keel::Allocator *mr = nullptr);
void log2(const Value &x, keel::MutArrayRef<Value> outs, keel::Allocator *mr = nullptr);
[[nodiscard]] Value log1p(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value pow2(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value pow2(const Value &f, const Value &e, keel::Allocator *mr = nullptr);
[[nodiscard]] Value sqrt(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value realsqrt(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value reallog(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value cbrt(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value nthroot(const Value &x, const Value &n, keel::Allocator *mr = nullptr);
[[nodiscard]] Value hypot(const Value &x, const Value &y, keel::Allocator *mr = nullptr);
[[nodiscard]] Value pow(const Value &x, const Value &y, keel::Allocator *mr = nullptr);
[[nodiscard]] Value realpow(const Value &x, const Value &y, keel::Allocator *mr = nullptr);

// ── Complex Numbers ──────────────────────────────────────────────────────
[[nodiscard]] Value real(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value imag(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value conj(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value angle(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value abs(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value complex(const Value &re, keel::Allocator *mr = nullptr);
[[nodiscard]] Value complex(const Value &re, const Value &im, keel::Allocator *mr = nullptr);
[[nodiscard]] Value cplxpair(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value cplxpair(const Value &x, keel::f64 tol, keel::i32 dim = 0, keel::Allocator *mr = nullptr);
[[nodiscard]] Value cplxpair(const Value &x, const Value &tol, const Value &dim = Value(), keel::Allocator *mr = nullptr);
[[nodiscard]] Value sign(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value unwrap(const Value &p, keel::f64 tol = keel::kPi, keel::i32 dim = -1, keel::Allocator *mr = nullptr);
[[nodiscard]] Value isreal(const Value &x, keel::Allocator *mr = nullptr);

// ── Rounding & Remainder ─────────────────────────────────────────────────
[[nodiscard]] Value round(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value round(const Value &x, const Value &n, const Value &type = Value(), keel::Allocator *mr = nullptr);
[[nodiscard]] Value roundN(const Value &x, keel::i32 n, bool significant = false, keel::Allocator *mr = nullptr);
[[nodiscard]] Value floor(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value ceil(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value fix(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value subplus(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value mod(const Value &x, const Value &y, keel::Allocator *mr = nullptr);
[[nodiscard]] Value rem(const Value &x, const Value &y, keel::Allocator *mr = nullptr);

} // namespace numkit::sys

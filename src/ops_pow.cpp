// src/ops_pow.cpp
//
// Elementwise power (.^) over numkit::Value.

#include <keel/arena.h>
#include <keel/complex.h>
#include <keel/core.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/vmath.h>

#include <numkit/sys/broadcast.hpp>
#include <numkit/sys/coercions.hpp>
#include <numkit/sys/ops.hpp>
#include <numkit/sys/tensor_dispatch.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/value_factory.hpp>

namespace numkit::sys {
namespace {

bool powNeedsComplex(const Value &a, const Value &b)
{
    if (a.type() != ValueType::DOUBLE || b.type() != ValueType::DOUBLE)
        return false;
    auto negBase = [](keel::f64 x) { return x < 0.0; };
    auto fracExp = [](keel::f64 y) { return y != keel::floor(y); };
    if (a.isScalar() && b.isScalar())
        return negBase(a.toScalar()) && fracExp(b.toScalar());
    if (b.isScalar()) {
        if (!fracExp(b.toScalar())) return false;
        const keel::f64 *da = a.doubleData();
        for (keel::usize i = 0u; i < a.numel(); ++i)
            if (negBase(da[i])) return true;
        return false;
    }
    if (a.isScalar()) {
        if (!negBase(a.toScalar())) return false;
        const keel::f64 *db = b.doubleData();
        for (keel::usize i = 0u; i < b.numel(); ++i)
            if (fracExp(db[i])) return true;
        return false;
    }
    if (a.dims() == b.dims()) {
        const keel::f64 *da = a.doubleData(), *db = b.doubleData();
        for (keel::usize i = 0u; i < a.numel(); ++i)
            if (negBase(da[i]) && fracExp(db[i])) return true;
    }
    return false;
}

} // namespace

Value elementPower(const Value &a, const Value &b, keel::Allocator *mr)
{
    keel::Allocator *p = mr;
    if (a.isEmpty() || b.isEmpty())
        return emptyArithResult(a, b, p);
    if (a.type() == ValueType::LOGICAL || b.type() == ValueType::LOGICAL)
        return elementPower(a.isLogical() ? toDoubleArray(a, p) : a,
                            b.isLogical() ? toDoubleArray(b, p) : b, p);
    if (a.type() == ValueType::CHAR || b.type() == ValueType::CHAR)
        return elementPower(a.isChar() ? toDoubleArray(a, p) : a,
                            b.isChar() ? toDoubleArray(b, p) : b, p);
    if (a.isComplex() || b.isComplex()) {
        if (!(a.isScalar() && b.isScalar())) {
            const bool outSingle = a.type() == ValueType::COMPLEX_SINGLE || a.type() == ValueType::SINGLE ||
                                   b.type() == ValueType::COMPLEX_SINGLE || b.type() == ValueType::SINGLE;
            keel::ArenaTemp scratch = keel::get_scratch(p);
            if (outSingle) {
                if (a.isComplex() && b.isScalar()) {
                    const keel::c32 sb = b.toComplexSingle();
                    if (sb.imag() == 0.0f) {
                        const keel::f32 er = sb.real();
                        if (er == 2.0f)  return times(a, a, p);
                        if (er == 3.0f)  return times(times(a, a, p), a, p);
                        if (er == -1.0f) return rdivide(Value::scalar(1.0, p), a, p);
                        if (er == 0.5f) {
                            const auto av = a.viewComplexSingle(scratch);
                            auto r = createLikeUninit(a, ValueType::COMPLEX_SINGLE, p);
                            keel::vmath::sqrt<keel::c32>(av.data(), r.complexSingleDataMut(), a.numel());
                            return narrowComplexIfReal(r, p);
                        }
                    }
                    const auto av = a.viewComplexSingle(scratch);
                    auto r = createLikeUninit(a, ValueType::COMPLEX_SINGLE, p);
                    keel::vmath::pow_scalar<keel::c32>(av.data(), sb, r.complexSingleDataMut(), a.numel());
                    return narrowComplexIfReal(r, p);
                }
                if (a.isScalar() && b.isComplex()) {
                    const auto bv = b.viewComplexSingle(scratch);
                    auto r = createLikeUninit(b, ValueType::COMPLEX_SINGLE, p);
                    keel::vmath::scalar_pow<keel::c32>(a.toComplexSingle(), bv.data(), r.complexSingleDataMut(), b.numel());
                    return narrowComplexIfReal(r, p);
                }
                if (a.isComplex() && b.isComplex() && a.dims() == b.dims()) {
                    const auto av = a.viewComplexSingle(scratch);
                    const auto bv = b.viewComplexSingle(scratch);
                    auto r = createLikeUninit(a, ValueType::COMPLEX_SINGLE, p);
                    keel::vmath::pow<keel::c32>(av.data(), bv.data(), r.complexSingleDataMut(), a.numel());
                    return narrowComplexIfReal(r, p);
                }
            } else {
                if (a.isComplex() && b.isScalar()) {
                    const keel::c64 sb = b.toComplexScalar();
                    if (sb.imag() == 0.0) {
                        const keel::f64 er = sb.real();
                        if (er == 2.0)  return times(a, a, p);
                        if (er == 3.0)  return times(times(a, a, p), a, p);
                        if (er == -1.0) return rdivide(Value::scalar(1.0, p), a, p);
                        if (er == 0.5) {
                            auto r = createLikeUninit(a, ValueType::COMPLEX, p);
                            keel::vmath::sqrt<keel::c64>(a.complexData(), r.complexDataMut(), a.numel());
                            return narrowComplexIfReal(r, p);
                        }
                    }
                    auto r = createLikeUninit(a, ValueType::COMPLEX, p);
                    keel::vmath::pow_scalar<keel::c64>(a.complexData(), sb, r.complexDataMut(), a.numel());
                    return narrowComplexIfReal(r, p);
                }
                if (a.isScalar() && b.isComplex()) {
                    auto r = createLikeUninit(b, ValueType::COMPLEX, p);
                    keel::vmath::scalar_pow<keel::c64>(a.toComplexScalar(), b.complexData(), r.complexDataMut(), b.numel());
                    return narrowComplexIfReal(r, p);
                }
                if (a.isComplex() && b.isComplex() && a.dims() == b.dims()) {
                    auto r = createLikeUninit(a, ValueType::COMPLEX, p);
                    keel::vmath::pow<keel::c64>(a.complexData(), b.complexData(), r.complexDataMut(), a.numel());
                    return narrowComplexIfReal(r, p);
                }
            }
        }
        return elementwiseComplex(
            a, b, [](const keel::c64 &x, const keel::c64 &y) { return keel::pow(x, y); }, p);
    }
    if (a.type() == ValueType::DOUBLE && b.type() == ValueType::DOUBLE) {
        if (b.isScalar()) {
            const keel::f64 e = b.toScalar();
            if (e == 1.0)  return a;
            if (e == 2.0)  return times(a, a, p);
            if (e == 3.0)  return times(times(a, a, p), a, p);
            if (e == 4.0)  { Value sq = times(a, a, p); return times(sq, sq, p); }
            if (e == -1.0) return rdivide(Value::scalar(1.0, p), a, p);
            if (e == -2.0) { Value sq = times(a, a, p); return rdivide(Value::scalar(1.0, p), sq, p); }
        }
        if (powNeedsComplex(a, b)) {
            Value ca = a, cb = b;
            ca.promoteToComplex(p);
            cb.promoteToComplex(p);
            return elementPower(ca, cb, p);
        }
        if (!(a.isScalar() && b.isScalar())) {
            if (b.isScalar()) {
                const keel::f64 e = b.toScalar();
                if (e == 0.5) {
                    auto r = createLikeUninit(a, ValueType::DOUBLE, p);
                    keel::vmath::sqrt(a.doubleData(), r.doubleDataMut(), a.numel());
                    return r;
                }
                if (e == -0.5) {
                    auto r = createLikeUninit(a, ValueType::DOUBLE, p);
                    keel::vmath::sqrt(a.doubleData(), r.doubleDataMut(), a.numel());
                    return rdivide(Value::scalar(1.0, p), r, p);
                }
                if (e == (1.0 / 3.0)) {
                    auto r = createLikeUninit(a, ValueType::DOUBLE, p);
                    keel::vmath::cbrt(a.doubleData(), r.doubleDataMut(), a.numel());
                    return r;
                }
                auto r = createLikeUninit(a, ValueType::DOUBLE, p);
                keel::vmath::pow_scalar(a.doubleData(), e, r.doubleDataMut(), a.numel());
                return r;
            }
            if (a.isScalar()) {
                auto r = createLikeUninit(b, ValueType::DOUBLE, p);
                keel::vmath::scalar_pow(a.toScalar(), b.doubleData(), r.doubleDataMut(), b.numel());
                return r;
            }
            if (a.dims() == b.dims()) {
                auto r = createLikeUninit(a, ValueType::DOUBLE, p);
                keel::vmath::pow(a.doubleData(), b.doubleData(), r.doubleDataMut(), a.numel());
                return r;
            }
        }
        return elementwiseDouble(a, b, [](keel::f64 x, keel::f64 y) { return keel::pow(x, y); }, p);
    }
    if (a.type() == ValueType::SINGLE
        && (b.type() == ValueType::DOUBLE || b.type() == ValueType::SINGLE)
        && b.isScalar()) {
        const keel::f64 e = b.toScalar();
        if (e == 1.0)  return a;
        if (e == 2.0)  return times(a, a, p);
        if (e == 3.0)  return times(times(a, a, p), a, p);
        if (e == 4.0)  { Value sq = times(a, a, p); return times(sq, sq, p); }
        if (!a.isScalar()) {
            const keel::f32 ef = keel::as<keel::f32>(e);
            if (e == keel::floor(e)) {
                auto r = createLikeUninit(a, ValueType::SINGLE, p);
                keel::vmath::pow_scalar(a.singleData(), ef, r.singleDataMut(), a.numel());
                return r;
            }
            if (e == 0.5) {
                auto r = createLikeUninit(a, ValueType::SINGLE, p);
                if (keel::vmath::try_sqrt(a.singleData(), r.singleDataMut(), a.numel()))
                    return r;
            }
        }
    }
    if (a.type() == ValueType::SINGLE && b.type() == ValueType::SINGLE
        && !a.isScalar() && !b.isScalar() && a.dims() == b.dims()) {
        const keel::f32 *af = a.singleData();
        bool allNonNeg = true;
        const keel::usize n = a.numel();
        for (keel::usize i = 0u; i < n; ++i) {
            if (af[i] < 0.0f) { allNonNeg = false; break; }
        }
        if (allNonNeg) {
            auto r = createLikeUninit(a, ValueType::SINGLE, p);
            keel::vmath::pow(af, b.singleData(), r.singleDataMut(), n);
            return r;
        }
    }
    {
        auto r = dispatchIntegerBinaryOp(a, b, [](auto x, auto y) -> decltype(x) {
            keel::f64 res = keel::pow(keel::as<keel::f64>(x), keel::as<keel::f64>(y));
            if constexpr (keel::IsIntegral<decltype(x)>) {
                res = keel::round(res);
                if (res > keel::as<keel::f64>(keel::Limits<decltype(x)>::kMax))
                    return keel::Limits<decltype(x)>::kMax;
                if (res < keel::as<keel::f64>(keel::Limits<decltype(x)>::kMin))
                    return keel::Limits<decltype(x)>::kMin;
                return keel::as<decltype(x)>(res);
            } else {
                return keel::as<decltype(x)>(res);
            }
        }, p);
        if (!r.isUnset()) return r;
    }
    throw Error("Unsupported types for .^", 0, 0, "elementPower", "",
                 "numkit:elementPower:unsupportedTypes");
}

Value power(const Value &a, const Value &b, keel::Allocator *mr)
{
    return elementPower(a, b, mr);
}

} // namespace numkit::sys

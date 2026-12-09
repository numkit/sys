// src/elfun_modrem.cpp
//
// Modulo (mod) and remainder (rem) backed by keel::vmath.

#include <keel/core.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/vmath.h>

#include <numkit/sys/coercions.hpp>
#include <numkit/sys/elfun.hpp>
#include <numkit/sys/tensor_dispatch.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/value_factory.hpp>

#include "elfun_branch_cuts.hpp"

namespace numkit::sys {
namespace {

template <typename Op>
Value modRemImpl(const Value &a, const Value &b, Op op, keel::Allocator *mr)
{
    const bool ai = isIntegerType(a.type());
    const bool bi = isIntegerType(b.type());
    if (!ai && !bi)
        return elementwiseDouble(a, b, op, mr);
    Value ad = ai ? toDoubleArray(a, mr) : a;
    Value bd = bi ? toDoubleArray(b, mr) : b;
    Value r = elementwiseDouble(ad, bd, op, mr);
    return Value::convertSaturateRound(r, ai ? a.type() : b.type(), mr);
}

} // namespace

Value mod(const Value &a, const Value &b, keel::Allocator *mr)
{
    if (!a.isEmpty() && !b.isEmpty() && !a.isComplex() && !b.isComplex()) {
        if (a.type() == ValueType::DOUBLE && b.type() == ValueType::DOUBLE) {
            const bool aScalar = a.isScalar();
            const bool bScalar = b.isScalar();
            if (aScalar && bScalar) {
                const keel::f64 aa = a.toScalar(), bb = b.toScalar();
                return Value::scalar(bb != 0.0 ? aa - keel::floor(aa / bb) * bb : aa, mr);
            }
            if (!aScalar && bScalar) {
                Value r = createLikeUninit(a, ValueType::DOUBLE, mr);
                keel::vmath::mod_scalar(a.doubleData(), b.toScalar(), r.doubleDataMut(), a.numel());
                return r;
            }
            if (aScalar && !bScalar) {
                Value r = createLikeUninit(b, ValueType::DOUBLE, mr);
                keel::vmath::scalar_mod(a.toScalar(), b.doubleData(), r.doubleDataMut(), b.numel());
                return r;
            }
            return elfun_detail::dispatchRealBinarySameOrBroadcast(
                a, b,
                [](const keel::f32 *aa, const keel::f32 *bb, keel::f32 *out, keel::usize n) {
                    keel::vmath::mod(aa, bb, out, n);
                },
                [](const keel::f64 *aa, const keel::f64 *bb, keel::f64 *out, keel::usize n) {
                    keel::vmath::mod(aa, bb, out, n);
                },
                [](keel::f64 aa, keel::f64 bb) {
                    return bb != 0.0 ? aa - keel::floor(aa / bb) * bb : aa;
                },
                mr);
        }
        if ((a.type() == ValueType::SINGLE || b.type() == ValueType::SINGLE) &&
            !isIntegerType(a.type()) && !isIntegerType(b.type()) &&
            (a.type() == ValueType::SINGLE || a.type() == ValueType::DOUBLE) &&
            (b.type() == ValueType::SINGLE || b.type() == ValueType::DOUBLE)) {
            if (a.type() == ValueType::SINGLE && b.isScalar()) {
                Value r = createLikeUninit(a, ValueType::SINGLE, mr);
                keel::vmath::mod_scalar(a.singleData(), keel::as<keel::f32>(b.toScalar()),
                                        r.singleDataMut(), a.numel());
                return r;
            }
            if (b.type() == ValueType::SINGLE && a.isScalar()) {
                Value r = createLikeUninit(b, ValueType::SINGLE, mr);
                keel::vmath::scalar_mod(keel::as<keel::f32>(a.toScalar()), b.singleData(),
                                        r.singleDataMut(), b.numel());
                return r;
            }
            if (a.type() == ValueType::SINGLE && b.type() == ValueType::SINGLE) {
                return elfun_detail::dispatchRealBinarySameOrBroadcast(
                    a, b,
                    [](const keel::f32 *aa, const keel::f32 *bb, keel::f32 *out, keel::usize n) {
                        keel::vmath::mod(aa, bb, out, n);
                    },
                    [](const keel::f64 *aa, const keel::f64 *bb, keel::f64 *out, keel::usize n) {
                        keel::vmath::mod(aa, bb, out, n);
                    },
                    [](keel::f64 aa, keel::f64 bb) {
                        return bb != 0.0 ? aa - keel::floor(aa / bb) * bb : aa;
                    },
                    mr);
            }
        }
    }
    return modRemImpl(a, b,
                      [](keel::f64 aa, keel::f64 bb) {
                          return bb != 0.0 ? aa - keel::floor(aa / bb) * bb : aa;
                      },
                      mr);
}

Value rem(const Value &a, const Value &b, keel::Allocator *mr)
{
    if (!a.isEmpty() && !b.isEmpty() && !a.isComplex() && !b.isComplex()) {
        if (a.type() == ValueType::DOUBLE && b.type() == ValueType::DOUBLE) {
            const bool aScalar = a.isScalar();
            const bool bScalar = b.isScalar();
            if (aScalar && bScalar)
                return Value::scalar(keel::fmod(a.toScalar(), b.toScalar()), mr);
            if (!aScalar && bScalar) {
                Value r = createLikeUninit(a, ValueType::DOUBLE, mr);
                keel::vmath::rem_scalar(a.doubleData(), b.toScalar(), r.doubleDataMut(), a.numel());
                return r;
            }
            if (aScalar && !bScalar) {
                Value r = createLikeUninit(b, ValueType::DOUBLE, mr);
                keel::vmath::scalar_rem(a.toScalar(), b.doubleData(), r.doubleDataMut(), b.numel());
                return r;
            }
            return elfun_detail::dispatchRealBinarySameOrBroadcast(
                a, b,
                [](const keel::f32 *aa, const keel::f32 *bb, keel::f32 *out, keel::usize n) {
                    keel::vmath::rem(aa, bb, out, n);
                },
                [](const keel::f64 *aa, const keel::f64 *bb, keel::f64 *out, keel::usize n) {
                    keel::vmath::rem(aa, bb, out, n);
                },
                [](keel::f64 aa, keel::f64 bb) { return keel::fmod(aa, bb); },
                mr);
        }
        if ((a.type() == ValueType::SINGLE || b.type() == ValueType::SINGLE) &&
            !isIntegerType(a.type()) && !isIntegerType(b.type()) &&
            (a.type() == ValueType::SINGLE || a.type() == ValueType::DOUBLE) &&
            (b.type() == ValueType::SINGLE || b.type() == ValueType::DOUBLE)) {
            if (a.type() == ValueType::SINGLE && b.isScalar()) {
                Value r = createLikeUninit(a, ValueType::SINGLE, mr);
                keel::vmath::rem_scalar(a.singleData(), keel::as<keel::f32>(b.toScalar()),
                                        r.singleDataMut(), a.numel());
                return r;
            }
            if (b.type() == ValueType::SINGLE && a.isScalar()) {
                Value r = createLikeUninit(b, ValueType::SINGLE, mr);
                keel::vmath::scalar_rem(keel::as<keel::f32>(a.toScalar()), b.singleData(),
                                        r.singleDataMut(), b.numel());
                return r;
            }
            if (a.type() == ValueType::SINGLE && b.type() == ValueType::SINGLE) {
                return elfun_detail::dispatchRealBinarySameOrBroadcast(
                    a, b,
                    [](const keel::f32 *aa, const keel::f32 *bb, keel::f32 *out, keel::usize n) {
                        keel::vmath::rem(aa, bb, out, n);
                    },
                    [](const keel::f64 *aa, const keel::f64 *bb, keel::f64 *out, keel::usize n) {
                        keel::vmath::rem(aa, bb, out, n);
                    },
                    [](keel::f64 aa, keel::f64 bb) { return keel::fmod(aa, bb); },
                    mr);
            }
        }
    }
    return modRemImpl(a, b,
                      [](keel::f64 aa, keel::f64 bb) { return keel::fmod(aa, bb); }, mr);
}

} // namespace numkit::sys

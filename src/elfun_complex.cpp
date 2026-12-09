// src/elfun_complex.cpp
//
// Complex unaries (real, imag, conj, angle), constructors (complex, isreal),
// phase unwrapping (unwrap), and conjugate-pair sorting (cplxpair).

#include <keel/algo.h>
#include <keel/arena.h>
#include <keel/array.h>
#include <keel/complex.h>
#include <keel/core.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/vmath.h>

#include <numkit/sys/coercions.hpp>
#include <numkit/sys/elfun.hpp>
#include <numkit/sys/elfun_hint.hpp>
#include <numkit/sys/reductions.hpp>
#include <numkit/sys/tensor_dispatch.hpp>
#include <numkit/value/argcheck.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/value_factory.hpp>

#include "elfun_dispatch.hpp"

namespace numkit::sys {
namespace {

void cplxpairSlice(const keel::c64 *src, keel::usize stride, keel::usize len,
                   keel::f64 tol, keel::c64 *dst, keel::Allocator *scratchAlloc)
{
    if (len == 0u) return;
    if (len == 1u) {
        const keel::c64 z = src[0];
        if (keel::abs(z.imag()) > tol * keel::abs(z)) {
            throw Error("cplxpair: complex numbers could not be paired into complex conjugate pairs",
                        0, 0, "cplxpair", "", "numkit:cplxpair:ComplexValuesPaired");
        }
        dst[0] = z;
        return;
    }

    keel::Array<keel::c64> reals(scratchAlloc);
    keel::Array<keel::c64> cx(scratchAlloc);
    for (keel::usize k = 0u; k < len; ++k) {
        const keel::c64 z = src[k * stride];
        if (keel::abs(z.imag()) <= tol * keel::abs(z))
            reals.push_back(z);
        else
            cx.push_back(z);
    }
    if ((cx.size() % 2u) != 0u) {
        throw Error("cplxpair: complex numbers could not be paired into complex conjugate pairs",
                    0, 0, "cplxpair", "", "numkit:cplxpair:ComplexValuesPaired");
    }

    keel::sort(reals.begin(), reals.end(), [](const keel::c64 &a, const keel::c64 &b) {
        return a.real() < b.real();
    });
    keel::sort(cx.begin(), cx.end(), [](const keel::c64 &a, const keel::c64 &b) {
        if (a.real() != b.real()) return a.real() < b.real();
        return a.imag() < b.imag();
    });

    keel::Array<keel::u8> used(cx.size(), keel::u8{0u}, scratchAlloc);
    keel::usize outPos = 0u;
    for (keel::usize i = 0u; i < cx.size(); ++i) {
        if (used[i]) continue;
        const keel::c64 zi = cx[i];
        keel::usize match = cx.size();
        for (keel::usize j = i + 1u; j < cx.size(); ++j) {
            if (used[j]) continue;
            if (keel::abs(zi - keel::conj(cx[j])) <= tol * keel::abs(zi)) {
                match = j;
                break;
            }
        }
        if (match == cx.size()) {
            throw Error("cplxpair: complex numbers could not be paired into complex conjugate pairs",
                        0, 0, "cplxpair", "", "numkit:cplxpair:ComplexValuesPaired");
        }
        used[i] = 1u;
        used[match] = 1u;
        const keel::c64 zj = cx[match];
        if (zi.imag() <= zj.imag()) {
            dst[outPos * stride] = zi;
            dst[(outPos + 1u) * stride] = zj;
        } else {
            dst[outPos * stride] = zj;
            dst[(outPos + 1u) * stride] = zi;
        }
        outPos += 2u;
    }
    for (keel::usize k = 0u; k < reals.size(); ++k) {
        dst[(outPos + k) * stride] = reals[k];
    }
}

} // namespace

Value real(const Value &x, Value *hint, keel::Allocator *mr)
{
    if (!x.isComplex())
        return x;
    if (x.type() == ValueType::COMPLEX_SINGLE) {
        auto r = elfun_detail::allocOrSteal(x, ValueType::SINGLE, hint, mr);
        const keel::usize n = r.numel();
        if (n == 0u)
            return r;
        keel::vmath::real<keel::c32>(x.complexSingleData(), r.singleDataMut(), n);
        return r;
    }
    if (x.isScalar())
        return Value::scalar(x.toComplex().real(), mr);
    auto r = elfun_detail::allocOrSteal(x, ValueType::DOUBLE, hint, mr);
    if (r.numel() > 0u)
        keel::vmath::real<keel::c64>(x.complexData(), r.doubleDataMut(), r.numel());
    return r;
}

Value imag(const Value &x, Value *hint, keel::Allocator *mr)
{
    if (!x.isComplex()) {
        if (x.type() == ValueType::SINGLE)
            return createLike(x, ValueType::SINGLE, mr);
        if (x.isScalar())
            return Value::scalar(0.0, mr);
        return createLike(x, ValueType::DOUBLE, mr);
    }
    if (x.type() == ValueType::COMPLEX_SINGLE) {
        auto r = elfun_detail::allocOrSteal(x, ValueType::SINGLE, hint, mr);
        const keel::usize n = r.numel();
        if (n == 0u)
            return r;
        keel::vmath::imag<keel::c32>(x.complexSingleData(), r.singleDataMut(), n);
        return r;
    }
    if (x.isScalar())
        return Value::scalar(x.toComplex().imag(), mr);
    auto r = elfun_detail::allocOrSteal(x, ValueType::DOUBLE, hint, mr);
    if (r.numel() > 0u)
        keel::vmath::imag<keel::c64>(x.complexData(), r.doubleDataMut(), r.numel());
    return r;
}

Value conj(const Value &x, Value *hint, keel::Allocator *mr)
{
    if (!x.isComplex())
        return x;
    return elfun_detail::dispatchComplexBatch(
        x, hint,
        [](const auto *in, auto *out, keel::usize n) { keel::vmath::conj(in, out, n); },
        [](const keel::c64 &c) { return keel::conj(c); },
        mr);
}

Value angle(const Value &x, Value *hint, keel::Allocator *mr)
{
    if (x.isComplex()) {
        if (x.type() == ValueType::COMPLEX_SINGLE) {
            auto r = elfun_detail::allocOrSteal(x, ValueType::SINGLE, hint, mr);
            const keel::usize n = r.numel();
            if (n == 0u)
                return r;
            keel::vmath::arg<keel::c32>(x.complexSingleData(), r.singleDataMut(), n);
            return r;
        }
        if (x.isScalar())
            return Value::scalar(keel::arg(x.toComplex()), mr);
        auto r = elfun_detail::allocOrSteal(x, ValueType::DOUBLE, hint, mr);
        if (r.numel() > 0u)
            keel::vmath::arg<keel::c64>(x.complexData(), r.doubleDataMut(), r.numel());
        return r;
    }
    if (x.type() == ValueType::SINGLE) {
        auto r = elfun_detail::allocOrSteal(x, ValueType::SINGLE, hint, mr);
        const keel::usize n = r.numel();
        const keel::f32 *src = x.singleData();
        keel::f32 *dst = r.singleDataMut();
        for (keel::usize i = 0u; i < n; ++i)
            dst[i] = keel::atan2(0.0f, src[i]);
        return r;
    }
    if (x.type() == ValueType::DOUBLE && !x.isScalar()) {
        auto r = elfun_detail::allocOrSteal(x, ValueType::DOUBLE, hint, mr);
        const keel::usize n = r.numel();
        const keel::f64 *src = x.doubleData();
        keel::f64 *dst = r.doubleDataMut();
        for (keel::usize i = 0u; i < n; ++i)
            dst[i] = keel::atan2(0.0, src[i]);
        return r;
    }
    return unaryDouble(x, [](keel::f64 v) { return keel::atan2(0.0, v); }, mr);
}

Value real(const Value &x, keel::Allocator *mr)  { return real(x, nullptr, mr); }
Value imag(const Value &x, keel::Allocator *mr)  { return imag(x, nullptr, mr); }
Value conj(const Value &x, keel::Allocator *mr)  { return conj(x, nullptr, mr); }
Value angle(const Value &x, keel::Allocator *mr) { return angle(x, nullptr, mr); }

Value complex(const Value &re, keel::Allocator *mr)
{
    if (re.isComplex())
        return re;
    const bool outSingle = (re.type() == ValueType::SINGLE);
    if (re.isScalar() && !outSingle)
        return Value::complexScalar(re.toScalar(), 0.0, mr);
    const keel::usize n = re.numel();
    if (outSingle) {
        if (n == 0u)
            return createLike(re, ValueType::COMPLEX_SINGLE, mr);
        auto r = createLikeUninit(re, ValueType::COMPLEX_SINGLE, mr);
        keel::vmath::pack_complex_strided<keel::f32>(
            re.singleData(), 1u, nullptr, 0u, r.complexSingleDataMut(), n);
        return r;
    }
    if (n == 0u)
        return createLike(re, ValueType::COMPLEX, mr);
    auto r = createLikeUninit(re, ValueType::COMPLEX, mr);
    keel::c64 *dst = r.complexDataMut();
    if (re.type() == ValueType::DOUBLE) {
        keel::vmath::pack_complex_strided<keel::f64>(
            re.doubleData(), 1u, nullptr, 0u, dst, n);
        return r;
    }
    re.copyAsComplex({dst, n});
    return r;
}

Value complex(const Value &re, const Value &im, keel::Allocator *mr)
{
    if (im.isUnset())
        return complex(re, mr);
    const bool outSingle = (re.type() == ValueType::SINGLE || re.type() == ValueType::COMPLEX_SINGLE ||
                            im.type() == ValueType::SINGLE || im.type() == ValueType::COMPLEX_SINGLE);
    if (re.isScalar() && im.isScalar()) {
        if (outSingle)
            return Value::complexSingleScalar(keel::as<keel::f32>(re.toScalar()),
                                              keel::as<keel::f32>(im.toScalar()), mr);
        return Value::complexScalar(re.toScalar(), im.toScalar(), mr);
    }
    const Value &shape = re.isScalar() ? im : re;
    if (!re.isScalar() && !im.isScalar() && re.dims() != im.dims())
        throw Error("complex: real and imaginary parts must have matching dimensions",
                     0, 0, "complex", "", "numkit:complex:dimagree");
    const keel::usize n = shape.numel();
    const bool reSc = re.isScalar();
    const bool imSc = im.isScalar();
    if (outSingle) {
        if (n == 0u)
            return createLike(shape, ValueType::COMPLEX_SINGLE, mr);
        auto r = createLikeUninit(shape, ValueType::COMPLEX_SINGLE, mr);
        keel::c32 *dst = r.complexSingleDataMut();
        const keel::f32 reS = reSc ? keel::as<keel::f32>(re.toScalar()) : 0.0f;
        const keel::f32 imS = imSc ? keel::as<keel::f32>(im.toScalar()) : 0.0f;
        if ((re.type() == ValueType::SINGLE || reSc) && (im.type() == ValueType::SINGLE || imSc)) {
            keel::vmath::pack_complex_strided<keel::f32>(
                reSc ? &reS : re.singleData(), reSc ? 0u : 1u,
                imSc ? &imS : im.singleData(), imSc ? 0u : 1u,
                dst, n);
            return r;
        }
        keel::ArenaTemp scratch = keel::get_scratch(mr);
        const keel::ArrayRef<keel::f64> rev = reSc ? keel::ArrayRef<keel::f64>{} : re.viewDouble(scratch);
        const keel::ArrayRef<keel::f64> imv = imSc ? keel::ArrayRef<keel::f64>{} : im.viewDouble(scratch);
        for (keel::usize i = 0u; i < n; ++i) {
            const keel::f32 r0 = reSc ? reS : keel::as<keel::f32>(rev[i]);
            const keel::f32 i0 = imSc ? imS : keel::as<keel::f32>(imv[i]);
            dst[i] = keel::c32(r0, i0);
        }
        return r;
    }
    if (n == 0u)
        return createLike(shape, ValueType::COMPLEX, mr);
    auto r = createLikeUninit(shape, ValueType::COMPLEX, mr);
    keel::c64 *dst = r.complexDataMut();
    const keel::f64 reS = reSc ? re.toScalar() : 0.0;
    const keel::f64 imS = imSc ? im.toScalar() : 0.0;
    if ((re.type() == ValueType::DOUBLE || reSc) && (im.type() == ValueType::DOUBLE || imSc)) {
        keel::vmath::pack_complex_strided<keel::f64>(
            reSc ? &reS : re.doubleData(), reSc ? 0u : 1u,
            imSc ? &imS : im.doubleData(), imSc ? 0u : 1u,
            dst, n);
        return r;
    }
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    const keel::ArrayRef<keel::f64> rev = reSc ? keel::ArrayRef<keel::f64>{} : re.viewDouble(scratch);
    const keel::ArrayRef<keel::f64> imv = imSc ? keel::ArrayRef<keel::f64>{} : im.viewDouble(scratch);
    for (keel::usize i = 0u; i < n; ++i)
        dst[i] = keel::c64(reSc ? reS : rev[i], imSc ? imS : imv[i]);
    return r;
}

Value cplxpair(const Value &x, keel::f64 tol, keel::i32 dim, keel::Allocator *mr)
{
    const bool isSingle = (x.type() == ValueType::SINGLE || x.type() == ValueType::COMPLEX_SINGLE);
    if (x.isEmpty())
        return createLike(x, isSingle ? ValueType::SINGLE : ValueType::DOUBLE, mr);
    if (keel::is_nan(tol) || tol < 0.0 || tol >= 1.0) {
        throw Error("cplxpair: tolerance must be a real scalar in [0, 1)",
                    0, 0, "cplxpair", "", "numkit:cplxpair:WrongTol");
    }

    const keel::i32 d = resolveDim(x, dim, "cplxpair");
    const auto ext = bnoExtentForDim(x.dims(), d);
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    const auto cxIn = x.viewComplex(scratch);
    Value out = createLikeUninit(x, ValueType::COMPLEX, mr);
    keel::c64 *dst = out.complexDataMut();
    for (keel::usize oc = 0u; oc < ext.O; ++oc) {
        for (keel::usize b = 0u; b < ext.B; ++b) {
            const keel::usize base = oc * ext.B * ext.N + b;
            cplxpairSlice(cxIn.data() + base, ext.B, ext.N, tol, dst + base, scratch.allocator());
        }
    }
    Value res = narrowComplexIfReal(out, mr);
    return isSingle ? narrowDoubleToSingle(res, mr) : res;
}

Value cplxpair(const Value &x, keel::Allocator *mr)
{
    const bool isSingle = (x.type() == ValueType::SINGLE || x.type() == ValueType::COMPLEX_SINGLE);
    const keel::f64 epsVal = isSingle
        ? keel::as<keel::f64>(keel::Limits<keel::f32>::kEpsilon)
        : keel::Limits<keel::f64>::kEpsilon;
    return cplxpair(x, 100.0 * epsVal, 0, mr);
}

Value cplxpair(const Value &x, const Value &tol, const Value &dim, keel::Allocator *mr)
{
    const bool isSingle = (x.type() == ValueType::SINGLE || x.type() == ValueType::COMPLEX_SINGLE);
    const keel::f64 epsVal = isSingle
        ? keel::as<keel::f64>(keel::Limits<keel::f32>::kEpsilon)
        : keel::Limits<keel::f64>::kEpsilon;
    const keel::f64 tolVal = (tol.isUnset() || tol.isEmpty())
        ? (100.0 * epsVal)
        : argcheck::expectedReal(tol, 2u, "tol", "cplxpair");
    const keel::i32 dimVal = (dim.isUnset() || dim.isEmpty())
        ? 0
        : argcheck::dimArg(dim, "cplxpair");
    return cplxpair(x, tolVal, dimVal, mr);
}

Value isreal(const Value &x, keel::Allocator *mr)
{
    return Value::scalar(!x.isComplex() ? 1.0 : 0.0, mr);
}

Value unwrap(const Value &p, keel::f64 tol, keel::i32 /*dim*/, keel::Allocator *mr)
{
    if (p.isEmpty())
        return p;

    Value out = (p.type() != ValueType::DOUBLE) ? toDoubleArray(p, mr) : Value(p);
    keel::f64 *data = out.doubleDataMut();
    const keel::usize n = out.numel();
    if (n <= 1u)
        return out;

    keel::f64 dp_corr = 0.0;
    for (keel::usize i = 1u; i < n; ++i) {
        const keel::f64 d = data[i] - data[i - 1u];
        if (d > tol) {
            const keel::f64 jumps = keel::floor((d + tol) / keel::kTau);
            dp_corr -= jumps * keel::kTau;
        } else if (d < -tol) {
            const keel::f64 jumps = keel::floor((-d + tol) / keel::kTau);
            dp_corr += jumps * keel::kTau;
        }
        data[i] += dp_corr;
    }
    return out;
}

} // namespace numkit::sys

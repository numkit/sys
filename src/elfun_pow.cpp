// src/elfun_pow.cpp
//
// Multi-output log2, pow2(f, e), nthroot, pow, and realpow.

#include <keel/complex.h>
#include <keel/core.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/vmath.h>

#include <numkit/sys/elfun.hpp>
#include <numkit/sys/tensor_dispatch.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/value_factory.hpp>

#include "elfun_dispatch.hpp"

namespace numkit::sys {

void log2(const Value &x, keel::MutArrayRef<Value> outs, keel::Allocator *mr)
{
    if (outs.empty())
        return;
    if (outs.size() == 1u) {
        outs[0] = log2(x, &outs[0], mr);
        return;
    }

    const keel::usize n = x.numel();
    if (n == 0u) {
        if (x.type() == ValueType::COMPLEX_SINGLE) {
            outs[0] = createLike(x, ValueType::COMPLEX_SINGLE, mr);
        } else if (x.type() == ValueType::COMPLEX) {
            outs[0] = createLike(x, ValueType::COMPLEX, mr);
        } else if (x.type() == ValueType::SINGLE) {
            outs[0] = createLike(x, ValueType::SINGLE, mr);
        } else {
            outs[0] = createLike(x, ValueType::DOUBLE, mr);
        }
        outs[1] = createLike(x, ValueType::DOUBLE, mr);
        return;
    }

    auto splitCx = []<typename RealT>(const keel::Complex<RealT> &z, keel::i32 &ei) noexcept
                       -> keel::Complex<RealT> {
        const RealT re = z.real();
        const RealT im = z.imag();
        if (!keel::is_finite(re) || !keel::is_finite(im)) {
            ei = 0;
            return z;
        }
        const RealT m = keel::max(keel::abs(re), keel::abs(im));
        if (m == RealT(0)) {
            ei = 0;
            return z;
        }
        (void)keel::frexp(m, &ei);
        return keel::Complex<RealT>(keel::ldexp(re, -ei), keel::ldexp(im, -ei));
    };

    if (x.type() == ValueType::COMPLEX_SINGLE) {
        Value f = elfun_detail::allocOrSteal(x, ValueType::COMPLEX_SINGLE, &outs[0], mr);
        Value e = createLikeUninit(x, ValueType::DOUBLE, mr);
        const keel::c32 *src = x.complexSingleData();
        keel::c32 *fd = f.complexSingleDataMut();
        keel::f64 *ed = e.doubleDataMut();
        for (keel::usize i = 0u; i < n; ++i) {
            keel::i32 ei = 0;
            fd[i] = splitCx(src[i], ei);
            ed[i] = keel::as<keel::f64>(ei);
        }
        outs[0] = elfun_detail::finishComplexResult(keel::move(f), mr);
        outs[1] = keel::move(e);
        return;
    }
    if (x.type() == ValueType::COMPLEX) {
        if (x.isScalar()) {
            keel::i32 ei = 0;
            const keel::c64 fv = splitCx(x.toComplex(), ei);
            outs[0] = narrowComplex(Value::complexScalar(fv, mr), mr);
            outs[1] = Value::scalar(keel::as<keel::f64>(ei), mr);
            return;
        }
        Value f = elfun_detail::allocOrSteal(x, ValueType::COMPLEX, &outs[0], mr);
        Value e = createLikeUninit(x, ValueType::DOUBLE, mr);
        const keel::c64 *src = x.complexData();
        keel::c64 *fd = f.complexDataMut();
        keel::f64 *ed = e.doubleDataMut();
        for (keel::usize i = 0u; i < n; ++i) {
            keel::i32 ei = 0;
            fd[i] = splitCx(src[i], ei);
            ed[i] = keel::as<keel::f64>(ei);
        }
        outs[0] = elfun_detail::finishComplexResult(keel::move(f), mr);
        outs[1] = keel::move(e);
        return;
    }

    if (x.type() == ValueType::SINGLE) {
        Value f = elfun_detail::allocOrSteal(x, ValueType::SINGLE, &outs[0], mr);
        Value e = createLikeUninit(x, ValueType::DOUBLE, mr);
        const keel::f32 *src = x.singleData();
        keel::f32 *fd = f.singleDataMut();
        keel::f64 *ed = e.doubleDataMut();
        for (keel::usize i = 0u; i < n; ++i) {
            const keel::f32 v = src[i];
            keel::i32 ei = 0;
            fd[i] = keel::is_finite(v) ? keel::frexp(v, &ei) : v;
            ed[i] = keel::as<keel::f64>(ei);
        }
        outs[0] = keel::move(f);
        outs[1] = keel::move(e);
        return;
    }

    if (x.isScalar()) {
        const keel::f64 v = x.toScalar();
        keel::i32 ei = 0;
        const keel::f64 fv = keel::is_finite(v) ? keel::frexp(v, &ei) : v;
        outs[0] = Value::scalar(fv, mr);
        outs[1] = Value::scalar(keel::as<keel::f64>(ei), mr);
        return;
    }

    Value f = elfun_detail::allocOrSteal(x, ValueType::DOUBLE, &outs[0], mr);
    Value e = createLikeUninit(x, ValueType::DOUBLE, mr);
    keel::f64 *fd = f.doubleDataMut();
    keel::f64 *ed = e.doubleDataMut();
    if (x.type() == ValueType::DOUBLE) {
        const keel::f64 *src = x.doubleData();
        for (keel::usize i = 0u; i < n; ++i) {
            const keel::f64 v = src[i];
            keel::i32 ei = 0;
            fd[i] = keel::is_finite(v) ? keel::frexp(v, &ei) : v;
            ed[i] = keel::as<keel::f64>(ei);
        }
    } else {
        x.copyAsDouble(fd);
        for (keel::usize i = 0u; i < n; ++i) {
            const keel::f64 v = fd[i];
            keel::i32 ei = 0;
            fd[i] = keel::is_finite(v) ? keel::frexp(v, &ei) : v;
            ed[i] = keel::as<keel::f64>(ei);
        }
    }
    outs[0] = keel::move(f);
    outs[1] = keel::move(e);
}

Value pow2(const Value &f, const Value &e, keel::Allocator *mr)
{
    if (e.isUnset())
        return pow2(f, nullptr, mr);
    if (!f.isEmpty() && !e.isEmpty() && !f.isComplex() && !e.isComplex() && e.isScalar()) {
        const keel::f64 ef = keel::floor(e.toScalar());
        if (f.type() == ValueType::DOUBLE && e.type() == ValueType::DOUBLE &&
            ef >= -1021.0 && ef <= 1022.0) {
            const keel::f64 scale = keel::ldexp(1.0, keel::as<keel::i32>(ef));
            if (f.isScalar())
                return Value::scalar(f.toScalar() * scale, mr);
            Value r = createLikeUninit(f, ValueType::DOUBLE, mr);
            keel::vmath::scale<keel::f64>(f.doubleData(), scale, r.doubleDataMut(), f.numel());
            return r;
        }
        if (f.type() == ValueType::SINGLE &&
            (e.type() == ValueType::SINGLE || e.type() == ValueType::DOUBLE) &&
            ef >= -125.0 && ef <= 126.0) {
            const keel::f32 scale = keel::as<keel::f32>(keel::ldexp(1.0, keel::as<keel::i32>(ef)));
            Value r = createLikeUninit(f, ValueType::SINGLE, mr);
            keel::vmath::scale<keel::f32>(f.singleData(), scale, r.singleDataMut(), f.numel());
            return r;
        }
    }
    return elementwiseDouble(f, e,
        [](keel::f64 ff, keel::f64 ee) {
            return keel::ldexp(ff, keel::as<keel::i32>(keel::floor(ee)));
        }, mr);
}

Value nthroot(const Value &x, const Value &n, keel::Allocator *mr)
{
    return elementwiseDouble(x, n, [](keel::f64 xv, keel::f64 nv) {
        if (nv == 0.0) return keel::kNaN;
        if (xv >= 0.0) return keel::pow(xv, 1.0 / nv);
        const keel::f64 rounded = keel::round(nv);
        if (rounded != nv) return keel::kNaN;
        const keel::i64 ni = keel::as<keel::i64>(rounded);
        if (ni % 2 == 0) return keel::kNaN;
        return -keel::pow(-xv, 1.0 / nv);
    }, mr);
}

Value pow(const Value &x, const Value &y, keel::Allocator *mr)
{
    if (!x.isComplex() && !y.isComplex()
        && x.type() == ValueType::DOUBLE && y.type() == ValueType::DOUBLE
        && !x.isEmpty() && !y.isEmpty()) {
        const bool xs = x.isScalar();
        const bool ys = y.isScalar();
        if (xs && ys)
            return Value::scalar(keel::pow(x.toScalar(), y.toScalar()), mr);
        if (!xs && ys) {
            const keel::f64 expVal = y.toScalar();
            if (x.doubleData()[0] >= 0.0 || expVal == keel::floor(expVal)) {
                Value r = createLikeUninit(x, ValueType::DOUBLE, mr);
                keel::vmath::pow_scalar(x.doubleData(), expVal, r.doubleDataMut(), x.numel());
                return r;
            }
        }
        if (xs && !ys && x.toScalar() >= 0.0) {
            Value r = createLikeUninit(y, ValueType::DOUBLE, mr);
            keel::vmath::scalar_pow(x.toScalar(), y.doubleData(), r.doubleDataMut(), y.numel());
            return r;
        }
        if (!xs && !ys && x.dims() == y.dims()) {
            Value r = createLikeUninit(x, ValueType::DOUBLE, mr);
            keel::vmath::pow(x.doubleData(), y.doubleData(), r.doubleDataMut(), x.numel());
            return r;
        }
    }
    return elementwiseDouble(x, y, [](keel::f64 xx, keel::f64 yy) { return keel::pow(xx, yy); }, mr);
}

Value realpow(const Value &x, const Value &y, keel::Allocator *mr)
{
    auto checkPair = [](keel::f64 xx, keel::f64 yy) {
        if (xx < 0.0 && yy != keel::floor(yy)) {
            throw Error("realpow produced complex result — use power(.^) instead");
        }
        return keel::pow(xx, yy);
    };
    return elementwiseDouble(x, y, checkPair, mr);
}

} // namespace numkit::sys

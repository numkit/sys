// src/elfun_coord.cpp
//
// Coordinate transforms: cart2pol, pol2cart, cart2sph, sph2cart.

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

namespace numkit::sys {

PolarPair cart2pol(const Value &x, const Value &y, keel::Allocator *mr)
{
    if (!x.isComplex() && !y.isComplex() && x.dims() == y.dims()) {
        if (x.type() == ValueType::DOUBLE && y.type() == ValueType::DOUBLE) {
            if (x.isScalar()) {
                const keel::f64 xx = x.toScalar(), yy = y.toScalar();
                return {Value::scalar(keel::atan2(yy, xx), mr),
                        Value::scalar(keel::hypot(xx, yy), mr)};
            }
            if (x.numel() == 0u)
                return {createLike(x, ValueType::DOUBLE, mr), createLike(x, ValueType::DOUBLE, mr)};
            Value theta = createLikeUninit(x, ValueType::DOUBLE, mr);
            Value rho   = createLikeUninit(x, ValueType::DOUBLE, mr);
            keel::vmath::cart2pol(x.doubleData(), y.doubleData(),
                                  theta.doubleDataMut(), rho.doubleDataMut(), x.numel());
            return {keel::move(theta), keel::move(rho)};
        }
        if (x.type() == ValueType::SINGLE && y.type() == ValueType::SINGLE) {
            if (x.numel() == 0u)
                return {createLike(x, ValueType::SINGLE, mr), createLike(x, ValueType::SINGLE, mr)};
            Value theta = createLikeUninit(x, ValueType::SINGLE, mr);
            Value rho   = createLikeUninit(x, ValueType::SINGLE, mr);
            keel::vmath::cart2pol(x.singleData(), y.singleData(),
                                  theta.singleDataMut(), rho.singleDataMut(), x.numel());
            return {keel::move(theta), keel::move(rho)};
        }
    }
    Value theta = atan2(y, x, mr);
    Value rho   = hypot(x, y, mr);
    return {keel::move(theta), keel::move(rho)};
}

CylTriple cart2pol(const Value &x, const Value &y, const Value &z, keel::Allocator *mr)
{
    auto [theta, rho] = cart2pol(x, y, mr);
    return {keel::move(theta), keel::move(rho), z};
}

CartPair pol2cart(const Value &theta, const Value &rho, keel::Allocator *mr)
{
    if (!theta.isComplex() && !rho.isComplex() && theta.dims() == rho.dims()) {
        if (theta.type() == ValueType::DOUBLE && rho.type() == ValueType::DOUBLE) {
            if (theta.isScalar()) {
                const keel::f64 t = theta.toScalar(), r = rho.toScalar();
                return {Value::scalar(r * keel::cos(t), mr),
                        Value::scalar(r * keel::sin(t), mr)};
            }
            if (theta.numel() == 0u)
                return {createLike(theta, ValueType::DOUBLE, mr), createLike(theta, ValueType::DOUBLE, mr)};
            Value xv = createLikeUninit(theta, ValueType::DOUBLE, mr);
            Value yv = createLikeUninit(theta, ValueType::DOUBLE, mr);
            keel::vmath::pol2cart(theta.doubleData(), rho.doubleData(),
                                  xv.doubleDataMut(), yv.doubleDataMut(), theta.numel());
            return {keel::move(xv), keel::move(yv)};
        }
        if (theta.type() == ValueType::SINGLE && rho.type() == ValueType::SINGLE) {
            if (theta.numel() == 0u)
                return {createLike(theta, ValueType::SINGLE, mr), createLike(theta, ValueType::SINGLE, mr)};
            Value xv = createLikeUninit(theta, ValueType::SINGLE, mr);
            Value yv = createLikeUninit(theta, ValueType::SINGLE, mr);
            keel::vmath::pol2cart(theta.singleData(), rho.singleData(),
                                  xv.singleDataMut(), yv.singleDataMut(), theta.numel());
            return {keel::move(xv), keel::move(yv)};
        }
    }
    Value xv = elementwiseDouble(rho, theta,
        [](keel::f64 r, keel::f64 t) { return r * keel::cos(t); }, mr);
    Value yv = elementwiseDouble(rho, theta,
        [](keel::f64 r, keel::f64 t) { return r * keel::sin(t); }, mr);
    return {keel::move(xv), keel::move(yv)};
}

CartTriple pol2cart(const Value &theta, const Value &rho, const Value &z, keel::Allocator *mr)
{
    auto [xv, yv] = pol2cart(theta, rho, mr);
    return {keel::move(xv), keel::move(yv), z};
}

SphTriple cart2sph(const Value &x, const Value &y, const Value &z, keel::Allocator *mr)
{
    if (!x.isComplex() && !y.isComplex() && !z.isComplex()
        && x.dims() == y.dims() && x.dims() == z.dims()) {
        if (x.type() == ValueType::DOUBLE && y.type() == ValueType::DOUBLE
            && z.type() == ValueType::DOUBLE && !x.isScalar()) {
            const keel::usize n = x.numel();
            if (n == 0u) {
                return {createLike(x, ValueType::DOUBLE, mr),
                        createLike(x, ValueType::DOUBLE, mr),
                        createLike(x, ValueType::DOUBLE, mr)};
            }
            Value az  = createLikeUninit(x, ValueType::DOUBLE, mr);
            Value rxy = createLikeUninit(x, ValueType::DOUBLE, mr);
            Value el  = createLikeUninit(x, ValueType::DOUBLE, mr);
            Value r   = createLikeUninit(x, ValueType::DOUBLE, mr);
            keel::vmath::cart2pol(x.doubleData(), y.doubleData(),
                                  az.doubleDataMut(), rxy.doubleDataMut(), n);
            keel::vmath::atan2(z.doubleData(), rxy.doubleData(), el.doubleDataMut(), n);
            keel::vmath::hypot(rxy.doubleData(), z.doubleData(), r.doubleDataMut(), n);
            return {keel::move(az), keel::move(el), keel::move(r)};
        }
    }
    Value az  = atan2(y, x, mr);
    Value rxy = hypot(x, y, mr);
    Value el  = atan2(z, rxy, mr);
    Value r   = hypot(rxy, z, mr);
    return {keel::move(az), keel::move(el), keel::move(r)};
}

CartTriple sph2cart(const Value &az, const Value &el, const Value &r, keel::Allocator *mr)
{
    if (!az.isComplex() && !el.isComplex() && !r.isComplex()
        && az.dims() == el.dims() && az.dims() == r.dims()) {
        if (az.type() == ValueType::DOUBLE && el.type() == ValueType::DOUBLE
            && r.type() == ValueType::DOUBLE && !az.isScalar()) {
            const keel::usize n = az.numel();
            if (n == 0u) {
                return {createLike(az, ValueType::DOUBLE, mr),
                        createLike(az, ValueType::DOUBLE, mr),
                        createLike(az, ValueType::DOUBLE, mr)};
            }
            Value zv      = createLikeUninit(az, ValueType::DOUBLE, mr);
            Value rcos_el = createLikeUninit(az, ValueType::DOUBLE, mr);
            Value xv      = createLikeUninit(az, ValueType::DOUBLE, mr);
            Value yv      = createLikeUninit(az, ValueType::DOUBLE, mr);
            keel::vmath::pol2cart(el.doubleData(), r.doubleData(),
                                  rcos_el.doubleDataMut(), zv.doubleDataMut(), n);
            keel::vmath::pol2cart(az.doubleData(), rcos_el.doubleData(),
                                  xv.doubleDataMut(), yv.doubleDataMut(), n);
            return {keel::move(xv), keel::move(yv), keel::move(zv)};
        }
    }
    Value rcos_el = elementwiseDouble(r, el,
        [](keel::f64 rr, keel::f64 ee) { return rr * keel::cos(ee); }, mr);
    Value xv = elementwiseDouble(rcos_el, az,
        [](keel::f64 rce, keel::f64 aa) { return rce * keel::cos(aa); }, mr);
    Value yv = elementwiseDouble(rcos_el, az,
        [](keel::f64 rce, keel::f64 aa) { return rce * keel::sin(aa); }, mr);
    Value zv = elementwiseDouble(r, el,
        [](keel::f64 rr, keel::f64 ee) { return rr * keel::sin(ee); }, mr);
    return {keel::move(xv), keel::move(yv), keel::move(zv)};
}

Value cart2pol(keel::ArrayRef<Value> args, keel::Allocator *mr)
{
    if (args.size() < 2u)
        throw Error("cart2pol: requires at least 2 arguments (x, y)",
                     0, 0, "cart2pol", "", "numkit:cart2pol:nargin");
    return cart2pol(args[0], args[1], mr).theta;
}

Value pol2cart(keel::ArrayRef<Value> args, keel::Allocator *mr)
{
    if (args.size() < 2u)
        throw Error("pol2cart: requires at least 2 arguments (theta, rho)",
                     0, 0, "pol2cart", "", "numkit:pol2cart:nargin");
    return pol2cart(args[0], args[1], mr).x;
}

Value cart2sph(keel::ArrayRef<Value> args, keel::Allocator *mr)
{
    if (args.size() < 3u)
        throw Error("cart2sph: requires 3 arguments (x, y, z)",
                     0, 0, "cart2sph", "", "numkit:cart2sph:nargin");
    return cart2sph(args[0], args[1], args[2], mr).az;
}

Value sph2cart(keel::ArrayRef<Value> args, keel::Allocator *mr)
{
    if (args.size() < 3u)
        throw Error("sph2cart: requires 3 arguments (az, el, r)",
                     0, 0, "sph2cart", "", "numkit:sph2cart:nargin");
    return sph2cart(args[0], args[1], args[2], mr).x;
}

void cart2pol(const Value &x, const Value &y, const Value &z,
              keel::MutArrayRef<Value> outs, keel::Allocator *mr)
{
    if (outs.empty()) return;
    if (!z.isUnset()) {
        auto [theta, rho, zv] = cart2pol(x, y, z, mr);
        outs[0] = keel::move(theta);
        if (outs.size() > 1u) outs[1] = keel::move(rho);
        if (outs.size() > 2u) outs[2] = keel::move(zv);
        return;
    }
    auto [theta, rho] = cart2pol(x, y, mr);
    outs[0] = keel::move(theta);
    if (outs.size() > 1u) outs[1] = keel::move(rho);
}

void pol2cart(const Value &theta, const Value &rho, const Value &z,
              keel::MutArrayRef<Value> outs, keel::Allocator *mr)
{
    if (outs.empty()) return;
    if (!z.isUnset()) {
        auto [xv, yv, zv] = pol2cart(theta, rho, z, mr);
        outs[0] = keel::move(xv);
        if (outs.size() > 1u) outs[1] = keel::move(yv);
        if (outs.size() > 2u) outs[2] = keel::move(zv);
        return;
    }
    auto [xv, yv] = pol2cart(theta, rho, mr);
    outs[0] = keel::move(xv);
    if (outs.size() > 1u) outs[1] = keel::move(yv);
}

void cart2sph(const Value &x, const Value &y, const Value &z,
              keel::MutArrayRef<Value> outs, keel::Allocator *mr)
{
    if (outs.empty()) return;
    auto [az, el, r] = cart2sph(x, y, z, mr);
    outs[0] = keel::move(az);
    if (outs.size() > 1u) outs[1] = keel::move(el);
    if (outs.size() > 2u) outs[2] = keel::move(r);
}

void sph2cart(const Value &az, const Value &el, const Value &r,
              keel::MutArrayRef<Value> outs, keel::Allocator *mr)
{
    if (outs.empty()) return;
    auto [xv, yv, zv] = sph2cart(az, el, r, mr);
    outs[0] = keel::move(xv);
    if (outs.size() > 1u) outs[1] = keel::move(yv);
    if (outs.size() > 2u) outs[2] = keel::move(zv);
}

} // namespace numkit::sys
